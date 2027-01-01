#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_wgpu.h>
#include <imgui_internal.h>

#include <WebGPU/WgpDebugRenderer.h>
#include <WebGPU/WgpRenderer.h>

#include <engine/utils/BinaryIO.h>
#include <engine/animation/AnimationController.h>
#include <engine/thread/WorkQueue.h>
#include <engine/scene/ShapeNode.h>
#include <engine/input/GamePad.h>

#include <States/Menu.h>
#include <Entities/AnimatedCrowdEntity.h>

#include "Globals.h"
#include "Application.h"
#include "Navigation.h"

Navigation::Navigation(StateMachine& machine) : State(machine, States::NAVIGATION) {
	Application::SetCursorIcon(IDC_ARROW);
	EventDispatcher::AddKeyboardListener(this);
	EventDispatcher::AddMouseListener(this);

	m_camera.perspective(45.0f, static_cast<float>(Application::Width) / static_cast<float>(Application::Height), 0.1f, 1000.0f);

	float aspect = static_cast<float>(Application::Width) / static_cast<float>(Application::Height);
	m_camera.perspective(45.0f, aspect, 0.1f, 1000.0f);
	m_camera.orthographic(-80.0f * aspect, 80.0f * aspect, -80.0f, 80.0f, 1000.0f, -1000.0f);
	m_camera.lookAt(Vector3f(0.0f, 20.0f, -75.0f), Vector3f(0.0f, 0.0f, 0.0f), Vector3f(0.0f, 1.0f, 0.0f));
	m_camera.setRotationSpeed(0.1f);
	m_camera.setMovingSpeed(50.0f);
	m_trackball.reshape(Application::Width, Application::Height);

	AnimationManager::Get().getAnimation("beta_idle").loadAnimation("res/models/BetaLowpoly/Beta_Idle.ani", "beta_idle", false);
	AnimationManager::Get().getAnimation("beta_run").loadAnimation("res/models/BetaLowpoly/Beta_Run.ani", "beta_run", false);
	m_beta.loadModelUmd2("res/models/BetaLowpoly/Beta.mdl");
	m_beta.rotate(0.0f, 180.0f, 0.0f);

	AnimatedEntity::InitSkinBuffer(wgpContext.device);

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

	m_storageBuffer.createBuffer(200u * sizeof(Matrix4f), WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst);

	wgpContext.setClearColor({ 0.494f, 0.686f, 0.796f, 1.0f });
	wgpContext.OnDraw = std::bind(&Navigation::OnDraw, this, std::placeholders::_1, std::placeholders::_2);
	wgpContext.OnPostDraw = std::bind(&Navigation::OnPostDraw, this);

	WorkQueue::Init(8);
	m_octree = new Octree(m_camera, m_frustum, m_dt);
	m_octree->setUseCulling(m_useCulling);

	m_marker.buildCube({ -0.5f, -0.5f, -0.5f }, { 1.0f, 1.0f, 1.0f }, 1u, 1u, true, true);

	createShapes();
	createPhysics();
	m_navigationMesh = new NavigationMesh();
	createScene();

	m_navigationMesh->setPadding({ 0.0f, 10.0f, 0.0f });
	m_navigationMesh->setTileSize(8);

	m_navigationMesh->setCellSize(0.3);
	m_navigationMesh->setCellHeight(0.2f);

	m_navigationMesh->setAgentMaxSlope(45.0f);
	m_navigationMesh->setAgentMaxClimb(0.9f);
	m_navigationMesh->setAgentHeight(2.0f);
	m_navigationMesh->setAgentRadius(0.6f);
	m_navigationMesh->build();

	m_crowdManager = new CrowdManager();
	m_crowdManager->setNavigationMesh(m_navigationMesh);

	m_wgpModels.resize(7u);
	m_wgpModels[0].create(m_ground);
	m_wgpModels[1].create(m_cylinder);
	m_wgpModels[2].create(m_cube);
	m_wgpModels[3].create(m_cube14);
	m_wgpModels[4].create(m_cube17);
	m_wgpModels[5].create(m_marker);
	m_wgpModels[6].create(m_beta);

	wgpContext.addSahderModule("CULLING", "res/shader/culling.wgsl");
	wgpContext.createRenderPipeline("CULLING", "RP_CULLING", VL_PTN,
		{ wgpContext.createBindGroupLayout()
			.addUniformBuffer(0u, WGPUShaderStage_Vertex, sizeof(Uniforms))
			.addStorageBuffer(1u, WGPUShaderStage_Vertex, sizeof(Matrix4f), true)
			.build()
		},
		1u, WGPUPrimitiveTopology_TriangleList, WGPUTextureFormat_Undefined, WGPUTextureFormat_Undefined, WGPUCompareFunction_Less,
		{ DEPTH_STENCIL_STATE | BLEND_STATE | FRAGMENT_STATE, ColorMode::WRITE_RGBA, DepthMode::WRITE, StencilMode::DEFAULT, BlendMode::ALPHA_BLENDING, WGPUTextureFormat_Undefined, WGPUCullMode_Undefined }
	);

	m_bindGroup = wgpContext.createRenderBindGroup("RP_CULLING")
		.bindBuffer(0u, m_uniformBuffer.getBuffer(), sizeof(Uniforms))
		.bindBuffer(1u, m_storageBuffer.getBuffer(), wgpuBufferGetSize(m_storageBuffer.getBuffer()))
		.build();

	wgpContext.addSahderModule("ANIMATION", "res/shader/animation_new.wgsl");
	wgpContext.createRenderPipeline("ANIMATION", "RP_ANIMATION", VL_PTNWJ,
		{ wgpContext.createBindGroupLayout()
			.addUniformBuffer(0u, WGPUShaderStage_Vertex, sizeof(Uniforms))
			.addStorageBuffer(1u, WGPUShaderStage_Vertex, 16 * sizeof(float), true)
			.build()
		}
	);

	m_bindGroupAnimation = wgpContext.createRenderBindGroup("RP_ANIMATION")
		.bindBuffer(0u, m_uniformBuffer.getBuffer(), sizeof(Uniforms))
		.bindBuffer(1u, AnimatedEntity::GetSkinBuffer().getBuffer(), wgpuBufferGetSize(AnimatedEntity::GetSkinBuffer().getBuffer()))
		.build();
}

Navigation::~Navigation() {
	EventDispatcher::RemoveKeyboardListener(this);
	EventDispatcher::RemoveMouseListener(this);
	
	delete m_navigationMesh;
	m_navigationMesh = nullptr;

	delete m_crowdManager;
	m_crowdManager = nullptr;

	delete m_scene;
	delete m_octree;
}

void Navigation::OnCleanSate() {
	if (m_cleanState) {		
		WorkQueue::Shutdown();
		m_cleanState = false;
	}
}

void Navigation::fixedUpdate() {
	bltStepSimulation(m_fdt);
}

void Navigation::update() {
	
	Keyboard& keyboard = Keyboard::instance();
	Mouse& mouse = Mouse::instance();
	Vector3f direction = Vector3f();

	float dx = 0.0f;
	float dy = 0.0f;
	bool move = false;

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
	m_crowdManager->update(m_dt);

	m_uniforms.projection =  m_camera.getPerspectiveMatrix();
	m_uniforms.view = m_camera.getViewMatrix();
	m_uniforms.env = m_camera.getRotationMatrix();
	m_uniforms.model = m_trackball.getTransform();
	m_uniforms.normal = Matrix4f::GetNormalMatrix(m_camera.getViewMatrix() * m_uniforms.model);
	m_uniforms.camPosition = m_camera.getPosition();
	m_uniforms.lightVP = Matrix4f::IDENTITY;
	m_uniforms.shadow = Matrix4f::BIAS * m_uniforms.lightVP;
	m_uniforms.color = Vector4f(1.0f, 1.0f, 1.0f, 1.0f);	
	wgpuQueueWriteBuffer(wgpContext.queue, m_uniformBuffer.getBuffer(), 0u, &m_uniforms, sizeof(Uniforms));
	
	for (Entity* entity : m_entities) {
		entity->update(m_dt);
	}

	m_frustum.updateVertices(m_camera.getPerspectiveMatrix(), m_camera.getViewMatrix());
	m_frustum.updatePlane(m_camera.getPerspectiveMatrix(), m_camera.getViewMatrix());
	m_frustum.m_frustumSATData.calculate(m_frustum);

	m_octree->updateOctree();
}

void Navigation::render() {
	wgpDraw();
}

void Navigation::OnDraw(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor) {
	const auto& batches = m_octree->getOpaqueBatches().m_batches;
	uint32_t visibleCharacters = AnimatedEntity::UploadVisibleSkinMatrices(wgpContext.queue, batches);

	m_instances.clear();
	for (const Batch& batch : batches) {	
		if (batch.sortKey < 6) {
			m_instances.push_back(batch.octreeNode->getWorldTransformation());
		}
	}

	if (!m_instances.empty()) {
		wgpuQueueWriteBuffer(wgpContext.queue, m_storageBuffer.getBuffer(), 0u, m_instances.data(), m_instances.size() * sizeof(Matrix4f));
	}

	WGPURenderPassEncoder renderPassEncoder = wgpuCommandEncoderBeginRenderPass(commandEncoder, &renderPassDescriptor);
	uint32_t firstInstance = 0;
	{		
		wgpuRenderPassEncoderSetPipeline(renderPassEncoder, wgpContext.renderPipelines.at("RP_CULLING"));
		wgpuRenderPassEncoderSetBindGroup(renderPassEncoder, 0u, m_bindGroup, 0u, nullptr);

		if (!batches.empty()) {
			
			while (firstInstance < static_cast<uint32_t>(batches.size())) {
				int currentModelIdx = batches[firstInstance].sortKey;
				if (currentModelIdx == 6)
					break;

				uint32_t instanceCount = 1;
				while (firstInstance + instanceCount < batches.size() &&
					batches[firstInstance + instanceCount].sortKey == currentModelIdx) {
					++instanceCount;
				}
				m_wgpModels[currentModelIdx].drawRaw(renderPassEncoder, instanceCount, firstInstance);
				firstInstance += instanceCount;
			}
		}
		
	}
	
	if (visibleCharacters > 0) {
		wgpuRenderPassEncoderSetPipeline(renderPassEncoder, wgpContext.renderPipelines.at("RP_ANIMATION"));
		wgpuRenderPassEncoderSetBindGroup(renderPassEncoder, 0u, m_bindGroupAnimation, 0u, nullptr);

		int currentModelIdx = batches[firstInstance].sortKey;
		m_wgpModels[currentModelIdx].drawRaw(renderPassEncoder, visibleCharacters, 0u);	
	}

	wgpuRenderPassEncoderEnd(renderPassEncoder);
	wgpuRenderPassEncoderRelease(renderPassEncoder);

	if (m_debugNavigation) {
		m_navigationMesh->OnRenderDebug();
		m_crowdManager->OnRenderDebug();
	}
		
	if (m_debugTree)
		m_octree->OnDebug(OCTREE_DEBUG_NODES);

	if (m_debugNavigation || m_debugTree) {
		Matrix4f viewProjection = m_camera.getPerspectiveMatrix() * m_camera.getViewMatrix();
		viewProjection.copy(wgpContext.debugRenderer.getViewProjection());
		wgpDebugRendererOnDraw(commandEncoder, renderPassDescriptor);
	}

	if (m_drawUi)
	{
		WGPURenderPassColorAttachment renderPassColorAttachment = renderPassDescriptor.colorAttachments[0];
		renderPassColorAttachment.loadOp = WGPULoadOp::WGPULoadOp_Load;

		WGPURenderPassDescriptor rndrPssDscrptor = renderPassDescriptor;
		rndrPssDscrptor.colorAttachments = &renderPassColorAttachment;

		WGPURenderPassEncoder renderPassEncoder = wgpuCommandEncoderBeginRenderPass(commandEncoder, &rndrPssDscrptor);
		wgpuRenderPassEncoderSetViewport(renderPassEncoder, 0.0f, 0.0f, static_cast<float>(Application::Width), static_cast<float>(Application::Height), 0.0f, 1.0f);
		renderUi(renderPassEncoder);
		wgpuRenderPassEncoderEnd(renderPassEncoder);
		wgpuRenderPassEncoderRelease(renderPassEncoder);
	}
}

void Navigation::OnPostDraw() {

}

void Navigation::OnMouseMotion(const Event::MouseMoveEvent& event) {
	m_trackball.motion(event.x, event.y);
}

void Navigation::OnMouseButtonDown(const Event::MouseButtonEvent& event) {
	if (event.button == Event::MouseButtonEvent::BUTTON_LEFT) {
		if (m_mousePicker.clickAll(event.x, event.y, m_camera, nullptr)) {
			const BltMousePickCallbackAll& callbackAll = m_mousePicker.getCallbackAll();
			btVector3 pos = callbackAll.m_hitPointWorld[callbackAll.index];
			//spawnAgent({ pos[0], pos[1], pos[2] });
			//spawnCube({ pos[0], pos[1] + 0.5f, pos[2] });
			spawnBeta({ pos[0], pos[1], pos[2] });
		}
	}

	if (event.button == Event::MouseButtonEvent::BUTTON_RIGHT) {
		if (m_mousePicker.clickAll(event.x, event.y, m_camera, nullptr)) {
			const BltMousePickCallbackAll& callbackAll = m_mousePicker.getCallbackAll();
			btVector3 pos = callbackAll.m_hitPointWorld[callbackAll.index];
			NavVec3 pathPos = m_navigationMesh->findNearestPoint({ pos[0], pos[1], pos[2] }, { 1.0f, 1.0f, 1.0f });
			m_crowdManager->setCrowdTarget(pathPos);
		}
		Mouse::instance().attach(Application::GetWindow(), true, true, true);
	}	
}

void Navigation::OnMouseButtonUp(const Event::MouseButtonEvent& event) {
	if (event.button == Event::MouseButtonEvent::BUTTON_LEFT) {

	}

	if (event.button == Event::MouseButtonEvent::BUTTON_RIGHT)
		Mouse::instance().attach(Application::GetWindow(), false, false, true);
}

void Navigation::OnMouseWheel(const Event::MouseWheelEvent& event) {
	if (event.direction == 1u) {
		m_distance += 2.0f;
		m_distance = std::max(0.0f, std::min(m_distance, 150.0f));
		m_camera.setDistance(m_distance);
	}

	if (event.direction == 0u) {
		m_distance -= 2.0f;
		m_distance = std::max(0.0f, std::min(m_distance, 150.0f));
		m_camera.setDistance(m_distance);
	}
}

void Navigation::OnKeyDown(const Event::KeyboardEvent& event) {
#if DEVBUILD

	if (event.keyCode == VK_LMENU) {
		m_drawUi = !m_drawUi;
	}
#endif

	if (event.keyCode == VK_ESCAPE) {		
		wgpCleanState();
		m_cleanState = true;
		m_isRunning = false;
		m_machine.addStateAtBottom(new Menu(m_machine));
	}
}

void Navigation::OnKeyUp(const Event::KeyboardEvent& event) {

}

void Navigation::resize(int deltaW, int deltaH) {
	float aspect = static_cast<float>(Application::Width) / static_cast<float>(Application::Height);
	m_camera.perspective(45.0f, aspect, 0.1f, 1000.0f);
	m_camera.orthographic(-80.0f * aspect, 80.0f * aspect, -80.0f, 80.0f, 1000.0f, -1000.0f);
}

void Navigation::renderUi(const WGPURenderPassEncoder& renderPassEncoder) {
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
	ImGui::Checkbox("Debug Navigtion", &m_debugNavigation);
	ImGui::Checkbox("Debug Tree", &m_debugTree);
	if (ImGui::Checkbox("Use Culling", &m_useCulling)) {
		m_octree->setUseCulling(m_useCulling);
	}
	ImGui::End();
	ImGui::Render();
	ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), renderPassEncoder);
}

void Navigation::createShapes() {
	Utils::MdlIO mdlConverter;
	std::vector<float> vertexBuffer;
	std::vector<unsigned int> indexBuffer;

	mdlConverter.mdlToBuffer("res/models/mdls/pCube2.mdl", 1.0f, vertexBuffer, indexBuffer);
	m_ground.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/pCylinder2.mdl", 1.0f, vertexBuffer, indexBuffer);
	m_cylinder.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/pCube3.mdl", 1.0f, vertexBuffer, indexBuffer);
	m_cube.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/pCube14.mdl", 1.0f, vertexBuffer, indexBuffer);
	m_cube14.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/pCube17.mdl", 1.0f, vertexBuffer, indexBuffer);
	m_cube17.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();
}
void Navigation::createPhysics() {
	m_groundObject = bltContext.addStaticObject(BltContext::BtTransform(btVector3(0.0f, 0.0f, 0.0f)), bltContext.createConvexHullShape(&m_ground, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(23.2655f, -0.414571f, -24.8348f)), bltContext.createConvexHullShape(&m_cylinder, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-0.0426907f, 2.31663f, -9.42164f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-14.0839f, 2.31663f, 1.92646f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-11.4615f, 2.31663f, -22.13f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-21.9248f, 2.31663f, -8.26868f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-6.17903f, 2.31663f, 6.16944f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);

	bltContext.addStaticObject(BltContext::BtTransform(btVector3(22.4007f, 2.30943f, -9.9086f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.71352f, 1.0f, 3.86812f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-26.3652f, 2.36106f, -20.859f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.71352f, 1.0f, 3.86812f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-26.3652f, 2.36106f, -9.20306f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.71352f, 1.0f, 3.86812f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-26.3652f, 2.36106f, -32.5239f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.71352f, 1.0f, 3.86812f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-26.3652f, 2.36106f, -44.1777f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.71352f, 1.0f, 3.86812f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);


	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-22.3009f, 2.33817f, -31.3599f)), bltContext.createConvexHullShape(&m_cube14, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-26.3652f, 2.36106f, 16.6828f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.71352f, 1.0f, 3.86812f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(22.4007f, 2.30943f, -40.1603f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.71352f, 1.0f, 3.86812f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);

	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-26.3733f, 4.53696f, -18.4788f)), bltContext.createConvexHullShape(&m_cube17, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(11.2092f, 2.31663f, -30.8257f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(-30.3823f, 2.33817f, -42.2312f), btQuaternion(0.0f, 1.0f, 0.0f, 0.0f)), bltContext.createConvexHullShape(&m_cube14, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
	bltContext.addStaticObject(BltContext::BtTransform(btVector3(18.3143f, 2.33817f, -13.2117f), btQuaternion(0.0f, 1.0f, 0.0f, 0.0f)), bltContext.createConvexHullShape(&m_cube14, btVector3(1.0f, 1.0f, 1.0f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);

	bltContext.addStaticObject(BltContext::BtTransform(btVector3(22.4007f, 2.30943f, 1.55447f)), bltContext.createConvexHullShape(&m_cube, btVector3(1.71352f, 1.0f, 3.86812f)), BltContext::CollisionTypes::PICKABLE_OBJECT, BltContext::CollisionTypes::MOUSEPICKER);
}

Navigable CreateNavigable(ShapeNode* shapeNode, bool recursive = false, bool copyBuffers = true) {
	Navigable nav;

	auto collect = [&](auto& self, Node* current) -> void {
		if (!current) {
			return;
		}

		if (auto* sn = dynamic_cast<ShapeNode*>(current)) {
			const Shape& shape = sn->getShape();
			const auto& vb = shape.getVertexBuffer();
			const auto& ib = shape.getIndexBuffer();
			const unsigned int stride = shape.getStride();

			if (!vb.empty() && stride > 0) {
				NavMeshSource src;
				if (copyBuffers) {
					src.copyFromBuffers(vb, ib, stride);
				}
				else {
					src.vertices = vb.data();
					src.vertexCount = static_cast<unsigned int>(vb.size()) / stride;
					src.stride = stride;
					src.indices = ib.empty() ? nullptr : ib.data();
					src.indexCount = static_cast<unsigned int>(ib.size());
				}

				std::memcpy(&src.worldTransform.m[0][0], &sn->getWorldTransformation()[0][0], sizeof(float) * 16);
				const auto& bb = sn->getWorldBoundingBox();
				src.worldBounds = NavBounds(
					NavVec3(bb.min[0], bb.min[1], bb.min[2]),
					NavVec3(bb.max[0], bb.max[1], bb.max[2])
				);

				nav.addSource(src);
			}
		}

		if (recursive) {
			for (const auto& child : current->getChildren()) {
				self(self, child.get());
			}
		}
		};

	collect(collect, shapeNode);
	return nav;
}

void Navigation::createScene() {
	m_scene = new SceneNode();
	m_scene->setOnChildAdded([this](Node* newNode) {
		if (auto* entity = dynamic_cast<AnimatedEntity*>(newNode)) {
			m_entities.push_back(entity);
		}
	});

	m_scene->setOnChildRemoved([this](Node* removedNode) {
		auto it = std::find(m_entities.begin(), m_entities.end(), removedNode);
		if (it != m_entities.end()) {
			std::iter_swap(it, m_entities.end() - 1);
			m_entities.pop_back();
		}
	});

	ShapeNode* shapeNode;
	shapeNode = m_scene->addChild<ShapeNode>(m_ground);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(0);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cylinder);
	shapeNode->setPosition(23.2655f, -0.414571f, -24.8348f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(1);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(-0.0426907f, 2.31663f, -9.42164f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(-14.0839f, 2.31663f, 1.92646f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(-11.4615f, 2.31663f, -22.13f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(-21.9248f, 2.31663f, -8.26868f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(-6.17903f, 2.31663f, 6.16944f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(22.4007f, 2.30943f, -9.9086f);
	shapeNode->setScale(1.71352f, 1.0f, 3.86812f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(-26.3652f, 2.36106f, -20.859f);
	shapeNode->setScale(1.71352f, 1.0f, 3.86812f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(-26.3652f, 2.36106f, -9.20306f);
	shapeNode->setScale(1.71352f, 1.0f, 3.86812f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(-26.3652f, 2.36106f, -32.5239f);
	shapeNode->setScale(1.71352f, 1.0f, 3.86812f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(-26.3652f, 2.36106f, -44.1777f);
	shapeNode->setScale(1.71352f, 1.0f, 3.86812f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube14);
	shapeNode->setPosition(-22.3009f, 2.33817f, -31.3599f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(3);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(-26.3652f, 2.36106f, 16.6828f);
	shapeNode->setScale(1.71352f, 1.0f, 3.86812f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(22.4007f, 2.30943f, -40.1603f);
	shapeNode->setScale(1.71352f, 1.0f, 3.86812f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube17);
	shapeNode->setPosition(-26.3733f, 4.53696f, -18.4788f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(4);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(11.2092f, 2.31663f, -30.8257f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube14);
	shapeNode->setPosition(-30.3823f, 2.33817f, -42.2312f);
	shapeNode->setOrientation(Quaternion(0.0f, 1.0f, 0.0f, 0.0f));
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(3);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube14);
	shapeNode->setPosition(18.3143f, 2.33817f, -13.2117f);
	shapeNode->setOrientation(Quaternion(0.0f, 1.0f, 0.0f, 0.0f));
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(3);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));

	shapeNode = m_scene->addChild<ShapeNode>(m_cube);
	shapeNode->setPosition(22.4007f, 2.30943f, 1.55447f);
	shapeNode->setScale(1.71352f, 1.0f, 3.86812f);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(2);
	m_navigationMesh->addNavigable(CreateNavigable(shapeNode));
}

void Navigation::spawnAgent(const Vector3f& pos) {
	CrowdAgent* agent = m_crowdManager->addAgent({ pos[0], pos[1], pos[2] });

	agent->setHeight(2.0f);
	agent->setMaxSpeed(6.0f);
	agent->setMaxAccel(10.0f);
	agent->setRadius(0.5f);
	agent->setNavigationPushiness(NAVIGATIONPUSHINESS_MEDIUM);
	agent->setSeparationWeight(m_separaionWeight);

	NavVec3 posNav = agent->getPosition();
}

void Navigation::spawnCube(const Vector3f& pos) {
	ShapeNode* shapeNode = m_scene->addChild<ShapeNode>(m_marker);
	shapeNode->setPosition(pos);
	shapeNode->OnOctreeSet(m_octree);
	shapeNode->setSortKey(5);
}

void Navigation::spawnBeta(const Vector3f& pos) {
	CrowdAgent* agent = m_crowdManager->addAgent({ pos[0], pos[1], pos[2] });
	agent->setHeight(2.0f);
	agent->setMaxSpeed(6.0f);
	agent->setMaxAccel(10.0f);
	agent->setRadius(0.5f);
	agent->setNavigationPushiness(NAVIGATIONPUSHINESS_MEDIUM);

	AnimatedCrowdEntity* beta = m_scene->addChild<AnimatedCrowdEntity>(m_beta, agent);
	beta->setIdleAnimation("beta_idle");
	beta->setMoveAnimation("beta_run");
	beta->setBlendTime(0.2f);
	beta->getAnimationController()->playExclusive("beta_idle", 0, true, 0.0f);
	beta->OnOctreeSet(m_octree);
	beta->setSortKey(6);
}