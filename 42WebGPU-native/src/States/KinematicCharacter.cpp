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

#include "Globals.h"
#include "Application.h"
#include "KinematicCharacter.h"

KinematicCharacter::KinematicCharacter(StateMachine& machine) : State(machine, States::ANIMATION_CULLING) {
	Application::SetCursorIcon(IDC_ARROW);
	EventDispatcher::AddKeyboardListener(this);
	EventDispatcher::AddMouseListener(this);

	m_camera.perspective(45.0f, static_cast<float>(Application::Width) / static_cast<float>(Application::Height), 0.1f, 1000.0f);

	float aspect = static_cast<float>(Application::Width) / static_cast<float>(Application::Height);
	m_camera.perspective(45.0f, aspect, 0.1f, 1000.0f);
	m_camera.orthographic(-80.0f * aspect, 80.0f * aspect, -80.0f, 80.0f, -1000.0f, 1000.0f);
	m_camera.lookAt(Vector3f(0.0f, 5.0f, -60.0f) + Vector3f(0.0f, 0.0f, m_distance), Vector3f(0.0f, 5.0f, -60.0f), Vector3f(0.0f, 1.0f, 0.0f));
	m_camera.lookAt(Vector3f(0.0f, 10.0f, 25.0f), Vector3f(0.0f, 2.0f, 0.0f) + Vector3f(0.0f, 0.0f, -1.0f), Vector3f(0.0f, 1.0f, 0.0f));
	m_camera.setRotationSpeed(m_rotationSpeed);
	m_camera.setMovingSpeed(15.0f);
	m_camera.setDistance(m_distance);

	m_view.lookAt(Vector3f(0.0f, 80.0f, 0.0f), Vector3f(0.0f, 80.0f - 1.0f, 0.0f), Vector3f(0.0f, 0.0f, 1.0f));
	m_view *= Matrix4f::Rotate(0.0f, 180.0f, 0.0f);

	m_trackball.reshape(Application::Width, Application::Height);

	AnimationManager::Get().getAnimation("idle").loadAnimation("res/models/BetaLowpoly/Beta_Idle.ani", "idle", false);
	AnimationManager::Get().getAnimation("run").loadAnimation("res/models/BetaLowpoly/Beta_Run.ani", "run", false);
	AnimationManager::Get().getAnimation("jump_start").loadAnimation("res/models/BetaLowpoly/Beta_JumpStart.ani", "jump_start", false);
	AnimationManager::Get().getAnimation("jump_loop").loadAnimation("res/models/BetaLowpoly/Beta_JumpLoop.ani", "jump_loop", false);

	m_model.loadModelUmd2("res/models/BetaLowpoly/Beta.mdl");

	m_wgpTexture.loadFromFile("res/textures/ProtoWhite256.jpg");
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

	m_storageBuffer.createBuffer(200u * sizeof(Matrix4f), WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst);

	wgpContext.setClearColor({ 0.494f, 0.686f, 0.796f, 1.0f });
	wgpContext.OnDraw = std::bind(&KinematicCharacter::OnDraw, this, std::placeholders::_1, std::placeholders::_2);
	wgpContext.OnPostDraw = std::bind(&KinematicCharacter::OnPostDraw, this);

	WorkQueue::Init(8);
	m_octree = new Octree(m_camera, m_frustum, m_dt);

	createShapes();
	createPhysics();
	createScene();

	m_wgpModels.resize(10u);
	m_wgpModels[0].create(m_baseShape);
	m_wgpModels[1].create(m_upperFloorShape);
	m_wgpModels[2].create(m_rampShape);
	m_wgpModels[3].create(m_ramp2Shape);
	m_wgpModels[4].create(m_ramp3Shape);
	m_wgpModels[5].create(m_liftShape);
	m_wgpModels[6].create(m_liftExteriorShape);
	m_wgpModels[7].create(m_liftButtonShape);
	m_wgpModels[8].create(m_diskShape);
	m_wgpModels[9].create(m_cylinderShape);
	
	m_character = new Character(m_model, m_lift, m_camera);
	m_character = m_scene->addChild<Character>(m_model, m_lift, m_camera);
	m_character->setSortKey(0);
	m_character->OnOctreeSet(m_octree);

	wgpContext.addSahderModule("ANIMATION", "res/shader/animation_new.wgsl");
	wgpContext.createRenderPipeline("ANIMATION", "RP_ANIMATION", VL_PTNWJ, 
		{ wgpContext.createBindGroupLayout()
			.addUniformBuffer(0u, WGPUShaderStage_Vertex, sizeof(Uniforms))
			.addStorageBuffer(1u, WGPUShaderStage_Vertex, 16 * sizeof(float), true)
			.build()
		}
	);

	m_bindGroup = wgpContext.createRenderBindGroup("RP_ANIMATION")
		.bindBuffer(0u, m_uniformBuffer.getBuffer(), sizeof(Uniforms))
		.bindBuffer(1u, AnimatedEntity::GetSkinBuffer().getBuffer(), wgpuBufferGetSize(AnimatedEntity::GetSkinBuffer().getBuffer()))
		.build();

	wgpContext.addSahderModule("SHAPE", "res/shader/shape.wgsl");
	wgpContext.createRenderPipeline("SHAPE", "RP_SHAPE", VL_PTN,
		{ wgpContext.createBindGroupLayout()
			.addUniformBuffer(0u, WGPUShaderStage_Vertex, sizeof(Uniforms))
			.addStorageBuffer(1u, WGPUShaderStage_Vertex, sizeof(Matrix4f), true)
		    .addSampler(2u, WGPUShaderStage_Fragment)
		    .addTexture2D(3u, WGPUShaderStage_Fragment)
			.build()
		}
	);

	m_bindGroupShape = wgpContext.createRenderBindGroup("RP_SHAPE")
		.bindBuffer(0u, m_uniformBuffer.getBuffer(), sizeof(Uniforms))
		.bindBuffer(1u, m_storageBuffer.getBuffer(), wgpuBufferGetSize(m_storageBuffer.getBuffer()))
		.bindSampler(2u, wgpContext.getSampler(SS_LINEAR_REPEAT))
		.bindTextureView(3u, m_wgpTexture.getTextureView())
		.build();

	WgpDebugRenderer::Get().init();	
}

KinematicCharacter::~KinematicCharacter() {
	EventDispatcher::RemoveKeyboardListener(this);
	EventDispatcher::RemoveMouseListener(this);
	AnimatedEntity::DestroySkinBuffer();
	m_uniformBuffer.markForDelete();

	delete m_scene;
	delete m_octree;

	WgpDebugRenderer::Get().shutDown();
	WorkQueue::Shutdown();
}

void KinematicCharacter::fixedUpdate() {
	m_character->processCollision();
	
	m_character->fixedUpdate(m_fdt);

	m_movingPlatform->fixedUpdate(m_fdt);
	m_splinePlatform->fixedUpdate(m_fdt);
	m_lift->fixedUpdate(m_fdt);

	m_character->handleCollision(m_kinematicPlatform1);
	m_character->handleCollision(m_kinematicPlatform2);
	m_character->handleCollision(m_kinematicLiftTrigger);

	m_character->handleCollisionButton(m_liftButtonTrigger);
	m_character->beginCollision();
	m_character->endCollision();

	m_character->fixedPostUpdate(m_fdt);
	Globals::physics->stepSimulation(m_fdt);
}

void KinematicCharacter::update() {
	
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

	Vector3f pos = m_character->getWorldPosition();
	m_camera.Camera::setTarget(pos);

	if (mouse.buttonDown(Mouse::MouseButton::BUTTON_RIGHT)) {
		dx = mouse.xDelta();
		dy = mouse.yDelta();
	}
	
	if (move || dx != 0.0f || dy != 0.0f) {
		if (dx || dy) {
			m_camera.rotate(dx, dy, pos);
			m_character->rotate(0.0f, -dx * m_rotationSpeed, 0.0f);
		}
	}

	btVector3 postion = m_character->getBtPosition();
	btVector3 cameraPosition = Physics::VectorFrom(m_camera.getPosition());

	float fraction = Physics::SweepSphere(postion, cameraPosition, 0.2f, Physics::collisiontypes::CAMERA, Physics::collisiontypes::FLOOR);
	if (m_prevFraction < fraction) {
		m_prevFraction += 0.85f * m_dt;
		if (m_prevFraction > fraction) m_prevFraction = fraction;
	}
	else {
		m_prevFraction = fraction;
	}

	cameraPosition.setInterpolate3(postion, cameraPosition, m_prevFraction);
	m_camera.setPosition(Physics::VectorFrom(cameraPosition));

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

	
	for (Entity* entity : m_entities) {
		entity->update(m_dt);
	}

	m_frustum.updateVertices(m_camera.getPerspectiveMatrix(), m_camera.getViewMatrix());
	m_frustum.updatePlane(m_camera.getPerspectiveMatrix(), m_camera.getViewMatrix());
	m_frustum.m_frustumSATData.calculate(m_frustum);

	m_octree->updateOctree();
}

void KinematicCharacter::render() {
	wgpDraw();
}

void KinematicCharacter::OnDraw(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor) {
	const auto& batches = m_octree->getOpaqueBatches().m_batches;
	uint32_t visibleCharacters = AnimatedEntity::UploadVisibleSkinMatrices(wgpContext.queue, batches);
	m_instances.clear();
	for (const Batch& batch : batches) {
		if (batch.sortKey > 0) {
			m_instances.push_back(batch.octreeNode->getWorldTransformation());
		}
	}

	if (!m_instances.empty()) {
		wgpuQueueWriteBuffer(wgpContext.queue, m_storageBuffer.getBuffer(), 0u, m_instances.data(), m_instances.size() * sizeof(Matrix4f));
	}
	
	WGPURenderPassEncoder renderPassEncoder = wgpuCommandEncoderBeginRenderPass(commandEncoder, &renderPassDescriptor);
	if (visibleCharacters > 0) {
		wgpuRenderPassEncoderSetPipeline(renderPassEncoder, wgpContext.renderPipelines.at("RP_ANIMATION"));
		wgpuRenderPassEncoderSetBindGroup(renderPassEncoder, 0u, m_bindGroup, 0u, nullptr);
		m_wgpModel.drawRaw(renderPassEncoder, visibleCharacters, 0u);
	}

	if (!m_instances.empty()) {
		wgpuRenderPassEncoderSetPipeline(renderPassEncoder, wgpContext.renderPipelines.at("RP_SHAPE"));
		wgpuRenderPassEncoderSetBindGroup(renderPassEncoder, 0u, m_bindGroupShape, 0u, nullptr);

		uint32_t firstInstance = 0;
		size_t batchIdx = visibleCharacters;
		while (batchIdx < batches.size()) {
			int currentModelIdx = batches[batchIdx].sortKey;
			uint32_t instanceCount = 1;
			while (batchIdx + instanceCount < batches.size() &&
				batches[batchIdx + instanceCount].sortKey == currentModelIdx) {
				++instanceCount;
			}
			m_wgpModels[currentModelIdx - 1].drawRaw(renderPassEncoder, instanceCount, firstInstance);
			firstInstance += instanceCount;
			batchIdx += instanceCount;
		}
	}

	wgpuRenderPassEncoderEnd(renderPassEncoder);
	wgpuRenderPassEncoderRelease(renderPassEncoder);

	if (m_debugTree) {
		m_octree->OnDebug(OCTREE_DEBUG_NODES | OCTREE_DEBUG_OCTANTS);		
	}

	if (m_overview) 
		m_frustum.OnRender({ 1.0f, 1.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 1.0f, 0.25f });
	
	Matrix4f viewProjection = m_overview ? m_camera.getOrthographicMatrix() * m_view : m_camera.getPerspectiveMatrix() * m_camera.getViewMatrix();
	viewProjection.copy(WgpDebugRenderer::Get().getViewProjection());

	WgpDebugRenderer::Get().OnDraw(commandEncoder, renderPassDescriptor);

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

void KinematicCharacter::OnPostDraw() {

}

void KinematicCharacter::OnMouseMotion(const Event::MouseMoveEvent& event) {
	m_trackball.motion(event.x, event.y);
}

void KinematicCharacter::OnMouseButtonDown(const Event::MouseButtonEvent& event) {
	if (event.button == Event::MouseButtonEvent::BUTTON_LEFT) {
		m_trackball.mouse(TrackBall::Button::ELeftButton, TrackBall::Modifier::ENoModifier, true, event.x, event.y);
		Mouse::instance().attach(Application::GetWindow(), false, true);
	}

	if (event.button == Event::MouseButtonEvent::BUTTON_RIGHT)
		Mouse::instance().attach(Application::GetWindow(), true, true, true);
}

void KinematicCharacter::OnMouseButtonUp(const Event::MouseButtonEvent& event) {
	if (event.button == Event::MouseButtonEvent::BUTTON_LEFT) {
		m_trackball.mouse(TrackBall::Button::ELeftButton, TrackBall::Modifier::ENoModifier, false, event.x, event.y);
		Mouse::instance().attach(Application::GetWindow(), false, true);
	}

	if (event.button == Event::MouseButtonEvent::BUTTON_RIGHT)
		Mouse::instance().attach(Application::GetWindow(), false, false, true);
}

void KinematicCharacter::OnMouseWheel(const Event::MouseWheelEvent& event) {

}

void KinematicCharacter::OnKeyDown(const Event::KeyboardEvent& event) {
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

void KinematicCharacter::OnKeyUp(const Event::KeyboardEvent& event) {

}

void KinematicCharacter::resize(int deltaW, int deltaH) {
	float aspect = static_cast<float>(Application::Width) / static_cast<float>(Application::Height);
	m_camera.perspective(45.0f, aspect, 0.1f, 1000.0f);
	m_camera.orthographic(-80.0f * aspect, 80.0f * aspect, -80.0f, 80.0f, -1000.0f, 1000.0f);
}

void KinematicCharacter::renderUi(const WGPURenderPassEncoder& renderPassEncoder) {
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
	ImGui::End();
	ImGui::Render();
	ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), renderPassEncoder);
}

void KinematicCharacter::createShapes() {
	Utils::MdlIO mdlConverter;
	std::vector<float> vertexBuffer;
	std::vector<unsigned int> indexBuffer;

	mdlConverter.mdlToBuffer("res/models/mdls/base.mdl", 0.01f, vertexBuffer, indexBuffer);
	m_baseShape.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/upperFloor.mdl", 0.01f, vertexBuffer, indexBuffer);
	m_upperFloorShape.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/ramp.mdl", 0.01f, vertexBuffer, indexBuffer);
	m_rampShape.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/ramp2.mdl", 0.01f, vertexBuffer, indexBuffer);
	m_ramp2Shape.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/ramp3.mdl", 0.01f, vertexBuffer, indexBuffer);
	m_ramp3Shape.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/Lift.mdl", 0.01f, vertexBuffer, indexBuffer);
	m_liftShape.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/Lift.mdl", { 0.01f, 0.03f, 0.01f }, vertexBuffer, indexBuffer);
	m_liftShapeExtend.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/liftExterior.mdl", 0.01f, vertexBuffer, indexBuffer);
	m_liftExteriorShape.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/disk.mdl", 0.01f, vertexBuffer, indexBuffer);
	m_diskShape.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/Cylinder.mdl", { 6.0f, 0.7f, 6.0f }, vertexBuffer, indexBuffer);
	m_cylinderShape.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();

	mdlConverter.mdlToBuffer("res/models/mdls/LiftButton.mdl", 0.01f, vertexBuffer, indexBuffer);
	m_liftButtonShape.fromBuffer(vertexBuffer, indexBuffer, 8);
	vertexBuffer.clear(); vertexBuffer.shrink_to_fit(); indexBuffer.clear(); indexBuffer.shrink_to_fit();
}

void KinematicCharacter::createPhysics() {
	
	Physics::AddStaticObject(Physics::BtTransform(btVector3(0.0f, -0.05f, 0.0f)), 
		new btConvexHullShape(
			reinterpret_cast<const btScalar*>(m_baseShape.getVertexBuffer().data()),
			static_cast<int>(m_baseShape.getVertexBuffer().size() / m_baseShape.getStride()),
			static_cast<int>(m_baseShape.getStride() * sizeof(float))
		),
		Physics::collisiontypes::FLOOR, Physics::collisiontypes::CHARACTER | Physics::collisiontypes::RAY | Physics::collisiontypes::CAMERA);
	
	Physics::AddStaticObject(Physics::BtTransform(btVector3(30.16f, 6.98797f, 10.0099f)), Physics::CreateCollisionShape(&m_upperFloorShape, btVector3(1.0f, 1.0f, 1.0f)), Physics::collisiontypes::FLOOR, Physics::collisiontypes::CHARACTER | Physics::collisiontypes::RAY | Physics::collisiontypes::CAMERA);

	Physics::AddStaticObject(Physics::BtTransform(btVector3(13.5771f, 6.23965f, 10.9272f)), Physics::CreateCollisionShape(&m_rampShape, btVector3(1.0f, 1.0f, 1.0f)), Physics::collisiontypes::FLOOR, Physics::collisiontypes::CHARACTER | Physics::collisiontypes::RAY | Physics::collisiontypes::CAMERA);
	
	Physics::AddStaticObject(Physics::BtTransform(btVector3(-22.8933f, 2.63165f, -23.6786f)), 
		new btConvexHullShape(
			reinterpret_cast<const btScalar*>(m_ramp2Shape.getVertexBuffer().data()),
			static_cast<int>(m_ramp2Shape.getVertexBuffer().size() / m_ramp2Shape.getStride()),
			static_cast<int>(m_ramp2Shape.getStride() * sizeof(float))
		),
		Physics::collisiontypes::FLOOR, Physics::collisiontypes::CHARACTER | Physics::collisiontypes::RAY | Physics::collisiontypes::CAMERA);
	
	Physics::AddStaticObject(Physics::BtTransform(btVector3(-15.2665f, 1.9782f, -43.135f)), 
		new btConvexHullShape(
			reinterpret_cast<const btScalar*>(m_ramp3Shape.getVertexBuffer().data()),
			static_cast<int>(m_ramp3Shape.getVertexBuffer().size() / m_ramp3Shape.getStride()),
			static_cast<int>(m_ramp3Shape.getStride() * sizeof(float))
		),
		Physics::collisiontypes::FLOOR, Physics::collisiontypes::CHARACTER | Physics::collisiontypes::RAY | Physics::collisiontypes::CAMERA);

	Physics::AddStaticObject(Physics::BtTransform(btVector3(35.6211f, 7.66765f, 10.4388f)), Physics::CreateCollisionShape(&m_liftExteriorShape, btVector3(1.0f, 1.0f, 1.0f)), Physics::collisiontypes::FLOOR, Physics::collisiontypes::CHARACTER | Physics::collisiontypes::RAY | Physics::collisiontypes::CAMERA);

	m_kinematicLift = Physics::AddKinematicObject(Physics::BtTransform(btVector3(35.5938f, 0.350185f, 10.4836f)), Physics::CreateCollisionShape(&m_liftShape, btVector3(1.0f, 1.0f, 1.0f)), Physics::collisiontypes::FLOOR, Physics::collisiontypes::CHARACTER | Physics::collisiontypes::RAY | Physics::collisiontypes::CAMERA);
	m_kinematicLiftTrigger = Physics::AddKinematicTrigger(Physics::BtTransform(btVector3(35.5938f, 0.350185f, 10.4836f)), Physics::CreateCollisionShape(&m_liftShape, btVector3(1.0f, 3.0f, 1.0f)), Physics::collisiontypes::FLOOR, Physics::collisiontypes::CHARACTER);
	m_liftButtonTrigger = Physics::AddKinematicTrigger(Physics::BtTransform(btVector3(35.5938f, 0.412104f, 10.4836f)), new btCylinderShape(btVector3(50.0f, 50.0f, 40.0f) * 0.01f), Physics::collisiontypes::FLOOR, Physics::collisiontypes::CHARACTER);

	m_kinematicPlatform1 = Physics::AddKinematicObject(Physics::BtTransform(btVector3(26.1357f, 7.00645f, -34.7563f)), Physics::CreateCollisionShape(&m_diskShape, btVector3(1.0f, 1.0f, 1.0f)), Physics::collisiontypes::FLOOR, Physics::collisiontypes::CHARACTER | Physics::collisiontypes::RAY | Physics::collisiontypes::CAMERA);
	m_kinematicPlatform2 = Physics::AddKinematicObject(Physics::BtTransform(btVector3(-0.294956f, 3.46579f, 28.3161f)), Physics::CreateCollisionShape(&m_cylinderShape, btVector3(1.0f, 1.0f, 1.0f)), Physics::collisiontypes::FLOOR, Physics::collisiontypes::CHARACTER | Physics::collisiontypes::RAY | Physics::collisiontypes::CAMERA);
}

void KinematicCharacter::createScene() {
	AnimatedEntity::InitSkinBuffer(wgpContext.device);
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
	shapeNode = m_scene->addChild<ShapeNode>(m_baseShape);
	shapeNode->setSortKey(1);
	shapeNode->setPosition(0.0f, 0.0f, 0.0f);
	shapeNode->OnOctreeSet(m_octree);

	shapeNode = m_scene->addChild<ShapeNode>(m_upperFloorShape);
	shapeNode->setSortKey(2);
	shapeNode->setPosition(30.16f, 6.98797f, 10.0099f);
	shapeNode->OnOctreeSet(m_octree);

	shapeNode = m_scene->addChild<ShapeNode>(m_rampShape);
	shapeNode->setSortKey(3);
	shapeNode->setPosition(13.5771f, 6.23965f, 10.9272f);
	shapeNode->OnOctreeSet(m_octree);

	shapeNode = m_scene->addChild<ShapeNode>(m_ramp2Shape);
	shapeNode->setSortKey(4);
	shapeNode->setPosition(-22.8933f, 2.63165f, -23.6786f);
	shapeNode->OnOctreeSet(m_octree);

	shapeNode = m_scene->addChild<ShapeNode>(m_ramp3Shape);
	shapeNode->setSortKey(5);
	shapeNode->setPosition(-15.2665f, 1.9782f, -43.135f);
	shapeNode->OnOctreeSet(m_octree);

	shapeNode = m_scene->addChild<ShapeNode>(m_liftShape);
	shapeNode->setSortKey(6);
	shapeNode->setPosition(35.5938f, 0.350185f, 10.4836f);
	shapeNode->setName("lift");
	shapeNode->OnOctreeSet(m_octree);

	shapeNode = m_scene->addChild<ShapeNode>(m_liftExteriorShape);
	shapeNode->setSortKey(7);
	shapeNode->setPosition(35.6211f, 7.66765f, 10.4388f);
	shapeNode->OnOctreeSet(m_octree);

	shapeNode = m_scene->addChild<ShapeNode>(m_liftButtonShape);
	shapeNode->setSortKey(8);
	shapeNode->setPosition(Vector3f(35.5938f, 0.350185f, 10.4836f) + Vector3f(0.0f, 0.0619186f, 0.0f));
	shapeNode->setName("button");
	shapeNode->OnOctreeSet(m_octree);

	shapeNode = m_scene->findChild<ShapeNode>("lift");
	m_lift = new Lift();
	m_lift->initialize(shapeNode, m_kinematicLift, shapeNode->getWorldPosition() + Vector3f(0, 6.8f, 0), m_scene->findChild<ShapeNode>("button"), m_liftButtonTrigger, m_kinematicLiftTrigger);
	m_kinematicLift->setUserPointer(shapeNode);
	m_kinematicLiftTrigger->setUserPointer(shapeNode);
	m_liftButtonTrigger->setUserPointer(m_lift);

	shapeNode = m_scene->addChild<ShapeNode>(m_diskShape);
	shapeNode->setSortKey(9);
	shapeNode->setPosition(26.1357f, 7.00645f, -34.7563f);
	shapeNode->setName("disk");
	shapeNode->OnOctreeSet(m_octree);

	m_movingPlatform = new MovingPlatform();
	m_movingPlatform->initialize(shapeNode, m_kinematicPlatform1, shapeNode->getWorldPosition() + Vector3f(0.0f, 0.0f, 20.0f));
	m_kinematicPlatform1->setUserPointer(m_scene->findChild<ShapeNode>("disk"));

	shapeNode = m_scene->addChild<ShapeNode>(m_cylinderShape);
	shapeNode->setSortKey(10);
	shapeNode->setPosition(-0.294956f, 3.46579f, 28.3161f);
	shapeNode->setName("cylinder");
	shapeNode->OnOctreeSet(m_octree);

	SceneNode* sceneNode;
	m_splinePath = new SplinePath();
	Vector3f offset = Vector3f(4.14317f, 0.5f, 35.1134f);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(-1.85441f, 7.34028f, 7.73154f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 0);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(12.3533f, 7.34028f, -1.41246f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 1);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(6.71511f, 7.34028f, -7.44203f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 2);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(-7.30396f, 7.34028f, -7.44203f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 3);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(-22.6731f, 7.34028f, -11.7417f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 4);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(-31.6409f, 7.34028f, -21.8727f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 5);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(-35.8832f, 4.98511f, -47.866f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 6);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(-45.9073f, 5.92764f, -52.7658f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 7);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(-50.1447f, 6.74262f, -41.1805f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 8);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(-50.1447f, 7.34028f, -21.4852f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 9);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(-48.1308f, 7.34028f, 1.13441f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 10);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(-23.4324f, 7.34028f, 11.1794f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 11);

	sceneNode = m_scene->addChild<SceneNode>();
	sceneNode->setPosition(Vector3f(-1.85441f, 7.34028f, 7.73154f) + offset);
	m_splinePath->AddControlPoint(sceneNode, 12);

	m_splinePath->SetControlledNode(m_scene->findChild<ShapeNode>("cylinder"));
	m_splinePath->SetInterpolationMode(CATMULL_ROM_FULL_CURVE);
	m_splinePath->SetSpeed(6.0f);

	m_splinePlatform = new SplinePlatform();
	m_splinePlatform->initialize(m_splinePath, m_kinematicPlatform2);
	m_kinematicPlatform2->setUserPointer(m_scene->findChild<ShapeNode>("cylinder"));
}