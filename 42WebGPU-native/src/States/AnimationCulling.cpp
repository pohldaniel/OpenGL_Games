#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_wgpu.h>
#include <imgui_internal.h>

#include <WebGPU/WgpDebugRenderer.h>
#include <WebGPU/WgpRenderer.h>

#include <engine/animation/AnimationController.h>

#include <engine/scene/ShapeNode.h>
#include <engine/input/GamePad.h>
#include <engine/WorkQueue.h>
#include <States/Menu.h>

#include "Globals.h"
#include "Application.h"
#include "AnimationCulling.h"

AnimationCulling::AnimationCulling(StateMachine& machine) : State(machine, States::ANIMATION_CULLING) {
	Application::SetCursorIcon(IDC_ARROW);
	EventDispatcher::AddKeyboardListener(this);
	EventDispatcher::AddMouseListener(this);

	m_camera.perspective(45.0f, static_cast<float>(Application::Width) / static_cast<float>(Application::Height), 0.1f, 1000.0f);

	float aspect = static_cast<float>(Application::Width) / static_cast<float>(Application::Height);
	m_camera.orthographic(-80.0f * aspect, 80.0f * aspect, -80.0f, 80.0f, -1000.0f, 1000.0f);
	m_view.lookAt(Vector3f(0.0f, 80.0f, 0.0f), Vector3f(0.0f, 80.0f - 1.0f, 0.0f), Vector3f(0.0f, 0.0f, 1.0f));
	m_view *= Matrix4f::Rotate(0.0f, 180.0f, 0.0f);

	m_camera.lookAt(Vector3f(0.0f, 2.0f, 10.0f), Vector3f(0.0f, 2.0f, 10.0f) + Vector3f(0.0f, 0.0f, -1.0f), Vector3f(0.0f, 1.0f, 0.0f));
	m_camera.setMovingSpeed(5.0f);
	m_camera.setRotationSpeed(0.1f);

	m_trackball.reshape(Application::Width, Application::Height);

	AnimationManager::Get().getAnimation("idle").loadAnimation("res/models/BetaLowpoly/Beta_Idle.ani", "idle", false);
	AnimationManager::Get().getAnimation("run").loadAnimation("res/models/BetaLowpoly/Beta_Run.ani", "run", false);
	m_model.loadModelUmd2("res/models/BetaLowpoly/Beta.mdl");
	m_model.rotate(0.0f, 180.0f, 0.0f);

	m_wgpModel.create(m_model);

	m_uniformBuffer.createBuffer(sizeof(Uniforms), WGPUBufferUsage_CopyDst | WGPUBufferUsage_Uniform);
	m_uniforms.projection = m_camera.getPerspectiveMatrix();
	m_uniforms.view = m_camera.getViewMatrix();
	m_uniforms.env = m_camera.getRotationMatrix();
	m_uniforms.model = Matrix4f::IDENTITY;
	m_uniforms.normal = Matrix4f::GetNormalMatrix(m_camera.getViewMatrix() * m_uniforms.model);
	m_uniforms.color = { 1.0f, 0.0f, 0.0f, 1.0f };
	m_uniforms.camPosition = m_camera.getPosition();
	m_uniforms.lightVP = Matrix4f::IDENTITY;
	m_uniforms.shadow = Matrix4f::BIAS * m_uniforms.lightVP;
	m_uniforms.lightPosition = Vector3f(50.0f, 100.0f, -100.0f);
	wgpuQueueWriteBuffer(wgpContext.queue, m_uniformBuffer.getBuffer(), 0, &m_uniforms, sizeof(Uniforms));

	m_skinBuffer1.createBuffer(sizeof(Matrix4f) * 96u, WGPUBufferUsage_CopyDst | WGPUBufferUsage_Storage);
	m_skinBuffer2.createBuffer(sizeof(Matrix4f) * 96u, WGPUBufferUsage_CopyDst | WGPUBufferUsage_Storage);

	wgpContext.setClearColor({ 0.494f, 0.686f, 0.796f, 1.0f });
	wgpContext.OnDraw = std::bind(&AnimationCulling::OnDraw, this, std::placeholders::_1, std::placeholders::_2);
	wgpContext.OnPostDraw = std::bind(&AnimationCulling::OnPostDraw, this);

	WorkQueue::Init(8);
	m_octree = new Octree(m_camera, m_frustum, m_dt);
	m_octree->initOcclusion(wgpContext.device, Application::Width, Application::Height, WGPUTextureFormat_Depth24Plus);
	m_octree->setUseOcclusionCulling(true);

	m_scene = new SceneNode();
	AnimationNode* child = m_scene->addChild<AnimationNode>(m_model);
	child->setSortKey(0);
	child->setUpdateSilent(true);
	child->setPosition(0.5f, 0.0f, 0.0f);
	child->OnOctreeSet(m_octree);
	node1 = child;
	m_animationController1.setAnimatable(node1);

	child = m_scene->addChild<AnimationNode>(m_model);
	child->setSortKey(0);
	child->setUpdateSilent(true);
	child->setPosition(-0.5f, 0.0f, 0.0f);
	child->OnOctreeSet(m_octree);
	node2 = child;
	m_animationController2.setAnimatable(node2);

	wgpContext.addSahderModule("OCCLUDER_DEPTH", "res/shader/occluder_depth.wgsl");
	wgpContext.createRenderPipeline("OCCLUDER_DEPTH", "RP_OCCLUDER_DEPTH", VL_PTN,
		{ wgpContext.createBindGroupLayout()
			.addUniformBuffer(0u, WGPUShaderStage_Vertex, sizeof(Uniforms))
			.addStorageBuffer(1u, WGPUShaderStage_Vertex, sizeof(Matrix4f), true)
			.build()
		},
		1u, WGPUPrimitiveTopology_TriangleList, WGPUTextureFormat_Undefined, WGPUTextureFormat_Depth24Plus, WGPUCompareFunction_Less,
		{ DEPTH_STENCIL_STATE, ColorMode::WRITE_NONE, DepthMode::WRITE, StencilMode::DEFAULT, BlendMode::ALPHA_BLENDING, WGPUTextureFormat_Undefined, WGPUCullMode_None }
	);

	wgpContext.addSahderModule("ANIMATION", "res/shader/animation_new.wgsl");
	wgpContext.createRenderPipeline("ANIMATION", "RP_ANIMATION", VL_PTNWJ, 
		{ wgpContext.createBindGroupLayout()
			.addUniformBuffer(0u, WGPUShaderStage_Vertex, sizeof(Uniforms))
			.addStorageBuffer(1u, WGPUShaderStage_Vertex, 16 * sizeof(float), true)
			.build()
		}, 1u);

	m_bindGroup1 = wgpContext.createRenderBindGroup("RP_ANIMATION")
		.bindBuffer(0u, m_uniformBuffer.getBuffer(), sizeof(Uniforms))
		.bindBuffer(1u, m_skinBuffer1.getBuffer(), wgpuBufferGetSize(m_skinBuffer1.getBuffer()))
		.build();

	m_bindGroup2 = wgpContext.createRenderBindGroup("RP_ANIMATION")
		.bindBuffer(0u, m_uniformBuffer.getBuffer(), sizeof(Uniforms))
		.bindBuffer(1u, m_skinBuffer2.getBuffer(), wgpuBufferGetSize(m_skinBuffer2.getBuffer()))
		.build();

	WgpDebugRenderer::Get().init();
}

AnimationCulling::~AnimationCulling() {
	EventDispatcher::RemoveKeyboardListener(this);
	EventDispatcher::RemoveMouseListener(this);

	m_uniformBuffer.markForDelete();
	m_skinBuffer1.markForDelete();
	m_skinBuffer2.markForDelete();

	wgpuBindGroupRelease(m_bindGroup1);
	m_bindGroup1 = nullptr;

	wgpuBindGroupRelease(m_bindGroup2);
	m_bindGroup2 = nullptr;

	delete m_scene;
	delete m_octree;

	WgpDebugRenderer::Get().shutDown();
	WorkQueue::Shutdown();
}

void AnimationCulling::fixedUpdate() {

}

void AnimationCulling::update() {
	Keyboard& keyboard = Keyboard::instance();
	Mouse& mouse = Mouse::instance();
	Vector3f direction = Vector3f();

	float dx = 0.0f;
	float dy = 0.0f;
	bool move = false;
	bool playerMove = false;

	if (keyboard.keyDown(Keyboard::KEY_W)) {
		direction += Vector3f(0.0f, 0.0f, 1.0f);
		move |= true;
	}

	if (keyboard.keyDown(Keyboard::KEY_S)) {
		direction += Vector3f(0.0f, 0.0f, -1.0f);
		move |= true;
	}

	if (keyboard.keyDown(Keyboard::KEY_A)) {
		direction += Vector3f(-1.0f, 0.0f, 0.0f);
		move |= true;
	}

	if (keyboard.keyDown(Keyboard::KEY_D)) {
		direction += Vector3f(1.0f, 0.0f, 0.0f);
		move |= true;
	}

	if (keyboard.keyDown(Keyboard::KEY_Q)) {
		direction += Vector3f(0.0f, -1.0f, 0.0f);
		move |= true;
	}

	if (keyboard.keyDown(Keyboard::KEY_E)) {
		direction += Vector3f(0.0f, 1.0f, 0.0f);
		move |= true;
	}

	if (keyboard.keyDown(Keyboard::KEY_UP)) {
		m_animationController1.fadeAndPlay("run", 0.25f);
		m_animationController2.fadeAndPlay("run", 0.25f);
		playerMove |= true;
	}

	if (mouse.buttonDown(Mouse::MouseButton::BUTTON_RIGHT)) {
		dx = mouse.xDelta();
		dy = mouse.yDelta();
	}

	if (move || dx != 0.0f || dy != 0.0f) {
		if (dx || dy) {
			m_camera.rotate(dx, dy);
		}

		if (move) {
			m_camera.move(direction * m_dt);
		}
	}
	m_trackball.idle();

	m_uniforms.projection = m_overview ? m_camera.getOrthographicMatrix() : m_camera.getPerspectiveMatrix();
	m_uniforms.view = m_overview ? m_view : m_camera.getViewMatrix();
	m_uniforms.env = m_camera.getRotationMatrix();
	m_uniforms.model = m_trackball.getTransform();
	m_uniforms.normal = Matrix4f::GetNormalMatrix(m_camera.getViewMatrix() * m_uniforms.model);
	m_uniforms.camPosition = m_camera.getPosition();
	m_uniforms.lightVP = Matrix4f::IDENTITY;
	m_uniforms.shadow = Matrix4f::BIAS * m_uniforms.lightVP;
	wgpuQueueWriteBuffer(wgpContext.queue, m_uniformBuffer.getBuffer(), 0u, &m_uniforms, sizeof(Uniforms));

	if (!playerMove) {
		m_animationController1.fadeAndPlay("idle", 0.2f, 0.25f);
		m_animationController2.fadeAndPlay("idle", 0.2f, 0.25f);
	}

	m_animationController1.update(m_dt);
	node1->update(m_dt);
	wgpuQueueWriteBuffer(wgpContext.queue, m_skinBuffer1.getBuffer(), 0u, node1->getSkinMatrices(), node1->getNumBones() * sizeof(Matrix4f));

	m_animationController2.update(m_dt);
	node2->update(m_dt);
	wgpuQueueWriteBuffer(wgpContext.queue, m_skinBuffer2.getBuffer(), 0u, node2->getSkinMatrices(), node2->getNumBones() * sizeof(Matrix4f));

	m_frustum.updatePlane(m_camera.getPerspectiveMatrix(), m_camera.getViewMatrix());
	m_frustum.updateVertices(m_camera.getPerspectiveMatrix(), m_camera.getViewMatrix());
	m_frustum.m_frustumSATData.calculate(m_frustum);

	//m_octree->updateFrameNumber();
	//m_octree->updateOctree();
}

void AnimationCulling::render() {
	wgpDraw();
}

void AnimationCulling::OnDraw(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor) {
	 {
		WGPURenderPassEncoder renderPassEncoder = wgpuCommandEncoderBeginRenderPass(commandEncoder, &renderPassDescriptor);
		wgpuRenderPassEncoderSetViewport(renderPassEncoder, 0.0f, 0.0f, static_cast<float>(Application::Width), static_cast<float>(Application::Height), 0.0f, 1.0f);
		wgpuRenderPassEncoderSetPipeline(renderPassEncoder, wgpContext.renderPipelines.at("RP_ANIMATION"));
		wgpuRenderPassEncoderSetBindGroup(renderPassEncoder, 0u, m_bindGroup1, 0u, nullptr);
		m_wgpModel.drawRaw(renderPassEncoder);
		wgpuRenderPassEncoderEnd(renderPassEncoder);
		wgpuRenderPassEncoderRelease(renderPassEncoder);
	}

	{
		 WGPURenderPassColorAttachment renderPassColorAttachment = renderPassDescriptor.colorAttachments[0];
		 renderPassColorAttachment.loadOp = WGPULoadOp::WGPULoadOp_Load;

		 WGPURenderPassDescriptor rndrPssDscrptor = renderPassDescriptor;
		 rndrPssDscrptor.colorAttachments = &renderPassColorAttachment;

		 WGPURenderPassEncoder renderPassEncoder = wgpuCommandEncoderBeginRenderPass(commandEncoder, &rndrPssDscrptor);
		wgpuRenderPassEncoderSetViewport(renderPassEncoder, 0.0f, 0.0f, static_cast<float>(Application::Width), static_cast<float>(Application::Height), 0.0f, 1.0f);
		wgpuRenderPassEncoderSetPipeline(renderPassEncoder, wgpContext.renderPipelines.at("RP_ANIMATION"));
		wgpuRenderPassEncoderSetBindGroup(renderPassEncoder, 0u, m_bindGroup2, 0u, nullptr);
		m_wgpModel.drawRaw(renderPassEncoder);
		wgpuRenderPassEncoderEnd(renderPassEncoder);
		wgpuRenderPassEncoderRelease(renderPassEncoder);
	}
}

void AnimationCulling::OnPostDraw() {
	//m_octree->OnPostDraw();
}

void AnimationCulling::OnMouseMotion(const Event::MouseMoveEvent& event) {
	m_trackball.motion(event.x, event.y);
}

void AnimationCulling::OnMouseButtonDown(const Event::MouseButtonEvent& event) {
	if (event.button == Event::MouseButtonEvent::BUTTON_LEFT) {
		m_trackball.mouse(TrackBall::Button::ELeftButton, TrackBall::Modifier::ENoModifier, true, event.x, event.y);
		Mouse::instance().attach(Application::GetWindow(), false, true);
	}

	if (event.button == Event::MouseButtonEvent::BUTTON_RIGHT)
		Mouse::instance().attach(Application::GetWindow(), true, true, true);
}

void AnimationCulling::OnMouseButtonUp(const Event::MouseButtonEvent& event) {
	if (event.button == Event::MouseButtonEvent::BUTTON_LEFT) {
		m_trackball.mouse(TrackBall::Button::ELeftButton, TrackBall::Modifier::ENoModifier, false, event.x, event.y);
		Mouse::instance().attach(Application::GetWindow(), false, true);
	}

	if (event.button == Event::MouseButtonEvent::BUTTON_RIGHT)
		Mouse::instance().attach(Application::GetWindow(), false, false, true);
}

void AnimationCulling::OnMouseWheel(const Event::MouseWheelEvent& event) {

}

void AnimationCulling::OnKeyDown(const Event::KeyboardEvent& event) {
#if DEVBUILD

	if (event.keyCode == VK_LMENU) {
		m_drawUi = !m_drawUi;
	}
#endif

	if (event.keyCode == VK_ESCAPE) {
		wgpCleanState();
		m_isRunning = false;
		m_machine.addStateAtBottom(new Menu(m_machine));
	}
}

void AnimationCulling::OnKeyUp(const Event::KeyboardEvent& event) {

}

void AnimationCulling::resize(int deltaW, int deltaH) {
	float aspect = static_cast<float>(Application::Width) / static_cast<float>(Application::Height);
	m_camera.perspective(45.0f, aspect, 0.1f, 1000.0f);
	m_camera.orthographic(-80.0f * aspect, 80.0f * aspect, -80.0f, 80.0f, -1000.0f, 1000.0f);
}

void AnimationCulling::renderUi(const WGPURenderPassEncoder& renderPassEncoder) {
	ImGui_ImplWGPU_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
		ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
		ImGuiWindowFlags_NoBackground;

	ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->Pos);
	ImGui::SetNextWindowSize(viewport->Size);
	ImGui::SetNextWindowViewport(viewport->ID);

	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::Begin("InvisibleWindow", nullptr, windowFlags);
	ImGui::PopStyleVar(3);

	ImGuiID dockSpaceId = ImGui::GetID("MainDockSpace");
	ImGui::DockSpace(dockSpaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);
	ImGui::End();

	if (m_initUi) {
		m_initUi = false;
		ImGuiID dock_id_left = ImGui::DockBuilderSplitNode(dockSpaceId, ImGuiDir_Left, 0.2f, nullptr, &dockSpaceId);
		ImGuiID dock_id_right = ImGui::DockBuilderSplitNode(dockSpaceId, ImGuiDir_Right, 0.2f, nullptr, &dockSpaceId);
		ImGuiID dock_id_down = ImGui::DockBuilderSplitNode(dockSpaceId, ImGuiDir_Down, 0.2f, nullptr, &dockSpaceId);
		ImGuiID dock_id_up = ImGui::DockBuilderSplitNode(dockSpaceId, ImGuiDir_Up, 0.2f, nullptr, &dockSpaceId);
		ImGui::DockBuilderDockWindow("Settings", dock_id_left);
	}

	ImGui::Begin("Settings", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
	const size_t drawnCount = m_octree->getOpaqueBatches().m_batches.size();
	ImGui::Text("Gezeichnete Objekte: %zu", drawnCount);
	ImGui::Checkbox("Overview", &m_overview);
	ImGui::Checkbox("Debug Tree", &m_debugTree);
	if (ImGui::Checkbox("Use Culling", &m_useCulling)) {
		m_octree->setUseCulling(m_useCulling);
	}
	if (ImGui::Checkbox("Occlusion Culling", &m_useOcclusion)) {
		m_octree->setUseOcclusionCulling(m_useOcclusion);
	}
	ImGui::End();
	ImGui::Render();
	ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), renderPassEncoder);
}