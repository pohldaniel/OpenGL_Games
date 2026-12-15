#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_wgpu.h>
#include <imgui_internal.h>

#include <WebGPU/WgpDebugRenderer.h>

#include <engine/scene/ShapeNode.h>
#include <engine/input/GamePad.h>
#include <engine/WorkQueue.h>
#include <States/Menu.h>

#include "Globals.h"
#include "Application.h"
#include "ShapeCulling.h"

ShapeCulling::ShapeCulling(StateMachine& machine) : State(machine, States::SHAPE_CULLING) {
	Application::SetCursorIcon(IDC_ARROW);
	EventDispatcher::AddKeyboardListener(this);
	EventDispatcher::AddMouseListener(this);

	m_camera.perspective(72.0f, static_cast<float>(Application::Width) / static_cast<float>(Application::Height), 0.1f, 1000.0f);

	float aspect = static_cast<float>(Application::Width) / static_cast<float>(Application::Height);
	m_camera.orthographic(-80.0f * aspect, 80.0f * aspect, -80.0f, 80.0f, -1000.0f, 1000.0f);
	m_view.lookAt(Vector3f(0.0f, 80.0f, 0.0f), Vector3f(0.0f, 80.0f - 1.0f, 0.0f), Vector3f(0.0f, 0.0f, 1.0f));
	m_view *= Matrix4f::Rotate(0.0f, 180.0f, 0.0f);

	m_camera.lookAt(Vector3f(0.0f, 0.0f, 50.0f), Vector3f(0.0f, 0.0f, 0.0f) + Vector3f(0.0f, 0.0f, -1.0f), Vector3f(0.0f, 1.0f, 0.0f));
	m_camera.setMovingSpeed(20.0f);
	m_camera.setRotationSpeed(0.1f);

	m_trackball.reshape(Application::Width, Application::Height);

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

	m_storageBuffer.createBuffer(8001u * sizeof(Matrix4f), WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst);

	wgpContext.setClearColor({ 0.0f, 0.25f, 0.5f, 1.0f });
	wgpContext.OnDraw = std::bind(&ShapeCulling::OnDraw, this, std::placeholders::_1, std::placeholders::_2);
	wgpContext.OnPostDraw = std::bind(&ShapeCulling::OnPostDraw, this);
	wgpContext.OnFrameEnd = std::bind(&ShapeCulling::OnFrameEnd, this);

	m_sphere.buildSphere({ 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f, 24u, 12u);
	m_cube.buildCube({ -1.0f, -1.0f, -1.0f }, { 2.0f, 2.0f, 2.0f }, 1u, 1u);
	m_jem.buildSphere({ 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f, 6u, 5u);
	m_jem.flatShading();
	m_cylinder.buildCylinder({ 0.0f, 0.0f, 0.0f }, 1.0f, 1.0f, 1.0f, true, true, 1u, 24u);
	m_cone.buildCylinder({ 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f, 1.0f, true, true, 1u, 24u);
	m_torus.buildTorus({ 0.0f, 0.0f, 0.0f }, 1.0f, 0.5f, 12u, 24u);
	m_dice.buildTorus({ 0.0f, 0.0f, 0.0f }, 1.0f, 0.5f, 8u, 8u);
	m_dice.flatShading();
	m_quad.buildQuadXY({ -50.0f, -50.0f, 0.0f }, { 100.0f, 100.0f }, 1u, 1u);

	std::array<const Shape*, 8> shapes = { &m_quad, &m_sphere, &m_cube, &m_torus, &m_jem, &m_cylinder, &m_cone, &m_dice };

	WorkQueue::Init(1);
	m_octree = new Octree(m_camera, m_frustum, m_dt);
	m_scene = new SceneNode();
	ShapeNode* child;
	for (int x = -10; x < 10; x++) {
		for (int y = -10; y < 10; y++) {
			for (int z = -10; z < 10; z++) {
				int modelIdx = (std::abs(x + y + z)) % 7 + 1;
				child = m_scene->addChild<ShapeNode>(*shapes[modelIdx]);
				child->setPosition(2.5f * x, 2.5f * y, 2.5f * z);
				child->setSortKey(modelIdx);
				child->OnOctreeSet(m_octree);
			}
		}
	}

	child = m_scene->addChild<ShapeNode>(m_quad);
	child->setPosition(0.0f, 0.0f, 35.0f);
	child->setSortKey(0);
	child->setOccluder(true);
	child->OnOctreeSet(m_octree);

	m_wgpModels.resize(8u);
	m_wgpModels[0].create(m_quad);
	m_wgpModels[1].create(m_sphere);
	m_wgpModels[2].create(m_cube);
	m_wgpModels[3].create(m_torus);
	m_wgpModels[4].create(m_jem);
	m_wgpModels[5].create(m_cylinder);
	m_wgpModels[6].create(m_cone);
	m_wgpModels[7].create(m_dice);
	

	wgpContext.addSahderModule("CULLING", "res/shader/culling.wgsl");
	wgpContext.createRenderPipeline("CULLING", "RP_CULLING", VL_PTN,
		{ wgpContext.createBindGroupLayout()
			.addUniformBuffer(0u, WGPUShaderStage_Vertex, sizeof(Uniforms))
		    .addStorageBuffer(1u, WGPUShaderStage_Vertex, sizeof(Matrix4f), true)
			.build() 
		}
	);

	m_bindGroup = wgpContext.createRenderBindGroup("RP_CULLING")
		.bindBuffer(0u, m_uniformBuffer.getBuffer(), sizeof(Uniforms))
		.bindBuffer(1u, m_storageBuffer.getBuffer(), 8001u * sizeof(Matrix4f))
		.build();

	WgpDebugRenderer::Get().init();

	m_occlusionCulling.init(wgpContext.device, wgpContext.depthFormat);
	m_octree->setUseOcclusionCulling(m_useOcclusion);
}

ShapeCulling::~ShapeCulling() {
	EventDispatcher::RemoveKeyboardListener(this);
	EventDispatcher::RemoveMouseListener(this);

	m_uniformBuffer.markForDelete();
	m_storageBuffer.markForDelete();

	wgpuBindGroupRelease(m_bindGroup);
	m_bindGroup = nullptr;
	m_occlusionCulling.shutdown();

	delete m_scene;
	delete m_octree;
	
	WgpDebugRenderer::Get().shutDown();
	WorkQueue::Shutdown();
}

void ShapeCulling::fixedUpdate() {

}

void ShapeCulling::update() {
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

	if (keyboard.keyDown(Keyboard::KEY_C)) {
		m_octree->setUseCulling(false);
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

	m_octree->setUseOcclusionCulling(m_useOcclusion);
	m_uniforms.projection = m_overview ? m_camera.getOrthographicMatrix() : m_camera.getPerspectiveMatrix();
	m_uniforms.view = m_overview ? m_view : m_camera.getViewMatrix();
	m_uniforms.env = m_camera.getRotationMatrix();
	m_uniforms.model = m_trackball.getTransform();
	m_uniforms.normal = Matrix4f::GetNormalMatrix(m_camera.getViewMatrix() * m_uniforms.model);
	m_uniforms.camPosition = m_camera.getPosition();
	m_uniforms.lightVP = Matrix4f::IDENTITY;
	m_uniforms.shadow = Matrix4f::BIAS * m_uniforms.lightVP;
	wgpuQueueWriteBuffer(wgpContext.queue, m_uniformBuffer.getBuffer(), 0u, &m_uniforms, sizeof(Uniforms));

	m_frustum.updatePlane(m_camera.getPerspectiveMatrix(), m_camera.getViewMatrix());
	m_frustum.updateVertices(m_camera.getPerspectiveMatrix(), m_camera.getViewMatrix());
	m_frustum.m_frustumSATData.calculate(m_frustum);

	m_octree->updateFrameNumber();
	m_octree->updateOctree();
}

void ShapeCulling::render() {
	wgpDraw();
}

void ShapeCulling::OnDraw(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor) {
	

	WGPURenderPassEncoder renderPassEncoder = wgpuCommandEncoderBeginRenderPass(commandEncoder, &renderPassDescriptor);

	wgpuRenderPassEncoderSetPipeline(renderPassEncoder, wgpContext.renderPipelines.at("RP_CULLING"));
	wgpuRenderPassEncoderSetBindGroup(renderPassEncoder, 0u, m_bindGroup, 0u, nullptr);

	const auto& batches = m_octree->getOpaqueBatches().m_batches;
	/*static size_t lastDrawnCount = SIZE_MAX;
	if (batches.size() != lastDrawnCount) {
		lastDrawnCount = batches.size();
		std::cout << "Gezeichnete Objekte: " << batches.size() << std::endl;
	}*/
	//std::cout << "LAST TESTED: " << m_occlusionCulling.getLastTestedCount() << " LAST VISIBILE " << m_occlusionCulling.getLastVisibleCount() << " GEZEICHNET: " << batches.size() << std::endl;
	//std::cout << "m_useOcclusion: "  << m_octree->getUseOcclusionCulling() << "  " << m_useOcclusion << " | pending: " << m_octree->getPendingOcclusionQueries().size() << std::endl;
	std::cout << " GEZEICHNET: " << batches.size() << std::endl;
	if (!batches.empty()) {
		m_instances.clear();
		m_instances.reserve(batches.size());
		for (const Batch& batch : batches) {			
			m_instances.push_back(batch.octreeNode->getWorldTransformation());
			
		}
		wgpuQueueWriteBuffer(wgpContext.queue, m_storageBuffer.getBuffer(), 0u, m_instances.data(), m_instances.size() * sizeof(Matrix4f));
		uint32_t firstInstance = 0;
		while (firstInstance < static_cast<uint32_t>(batches.size())) {
			int currentModelIdx = batches[firstInstance].sortKey;
			uint32_t instanceCount = 1;

			while (firstInstance + instanceCount < batches.size() &&
				batches[firstInstance + instanceCount].sortKey == currentModelIdx) {
				++instanceCount;
			}

			m_wgpModels[currentModelIdx].drawRaw(renderPassEncoder, instanceCount, firstInstance);

			firstInstance += instanceCount;
		}
	}
	wgpuRenderPassEncoderEnd(renderPassEncoder);
	wgpuRenderPassEncoderRelease(renderPassEncoder);

	if (m_useOcclusion && !m_overview && renderPassDescriptor.depthStencilAttachment != nullptr) {
		const auto& pendingOctants = m_octree->getPendingOcclusionQueries();
		if (!pendingOctants.empty()) {
			const size_t queryCount = std::min<size_t>(pendingOctants.size(), WgpOcclusionCulling::MAX_QUERIES);
			std::vector<WgpOcclusionCulling::QueryItem> queryItems;
			queryItems.reserve(queryCount);

			for (size_t i = 0; i < queryCount; ++i) {
				Octant* octant = pendingOctants[i];
				const BoundingBox& box = octant->getCullingBox();
				queryItems.push_back({ octant, box.getCenter(), box.getSize() });
			}

			float projection[16];
			(m_camera.getPerspectiveMatrix()).copy(projection);

			float view[16];
			(m_camera.getViewMatrix()).copy(view);

			if (m_occlusionCulling.encodeQueries(
				commandEncoder,
				wgpContext.queue,
				renderPassDescriptor.depthStencilAttachment->view,
				projection, 
				view,
				queryItems))
			{
				for (const auto& item : queryItems) {
					static_cast<Octant*>(item.userData)->setOcclusionQueryPending(true);
				}
			}
		}
	}

	if (m_debugTree) {
		//m_octree->OnRenderAABB({ 1.0f, 0.0f, 0.0f, 1.0f });
		
		/*const auto* results = m_octree->getOctantResults();
		for (size_t i = 0; i < NUM_OCTANT_TASKS; ++i) {
			for (const auto& [octant, planeMask] : results[i].octants) {
				octant->OnRenderAABB({ 1.0f, 0.0f, 0.0f, 1.0f });
			}
		}*/
		for (const Batch& batch : m_octree->getOpaqueBatches().m_batches) {
			batch.octreeNode->OnRenderAABB();
		}
	}

	if (m_overview) {		
		m_frustum.OnRender({ 1.0f, 1.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 1.0f, 0.25f });

		std::vector<Octant*> stack = { m_octree->getRoot() };
		while (!stack.empty()) {
			Octant* o = stack.back();
			stack.pop_back();

			if (!o->getOctreeNodes().empty()) {
				Vector4f col = { 0.0f, 1.0f, 0.0f, 1.0f }; // GRÜN  = VIS_VISIBLE (sichtbar)
				if (o->getVisibility() == VIS_OCCLUDED)
					col = { 1.0f, 0.0f, 0.0f, 1.0f };      // ROT   = VIS_OCCLUDED (verdeckt)
				else if (o->getVisibility() == VIS_OCCLUDED_UNKNOWN)
					col = { 1.0f, 0.5f, 0.0f, 1.0f };      // ORANGE = VIS_OCCLUDED_UNKNOWN
				else if (o->getVisibility() == VIS_VISIBLE_UNKNOWN)
					col = { 1.0f, 1.0f, 0.0f, 1.0f };      // GELB  = VIS_VISIBLE_UNKNOWN
				else if (o->getVisibility() == VIS_OUTSIDE_FRUSTUM)
					col = { 0.4f, 0.4f, 0.4f, 1.0f };      // GRAU  = Außerhalb Frustum

				o->OnRenderAABB(col);
			}

			for (size_t i = 0; i < NUM_OCTANTS; ++i) {
				if (Octant* c = o->getChild(i))
					stack.push_back(c);
			}
		}
	}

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

void ShapeCulling::OnPostDraw() {
	m_occlusionCulling.onPostSubmit();
	
}

void ShapeCulling::OnFrameEnd() {
	if (m_useOcclusion) {
		m_occlusionCulling.processResults([](void* userData, bool visible) {
			static_cast<Octant*>(userData)->OnOcclusionQueryResult(visible);
			});
	}
}

void ShapeCulling::OnMouseMotion(const Event::MouseMoveEvent& event) {
	m_trackball.motion(event.x, event.y);
}

void ShapeCulling::OnMouseButtonDown(const Event::MouseButtonEvent& event) {
	if (event.button == Event::MouseButtonEvent::BUTTON_LEFT) {
		m_trackball.mouse(TrackBall::Button::ELeftButton, TrackBall::Modifier::ENoModifier, true, event.x, event.y);
		Mouse::instance().attach(Application::GetWindow(), false, true);
	}

	if (event.button == Event::MouseButtonEvent::BUTTON_RIGHT)
		Mouse::instance().attach(Application::GetWindow(), true, true, true);
}

void ShapeCulling::OnMouseButtonUp(const Event::MouseButtonEvent& event) {
	if (event.button == Event::MouseButtonEvent::BUTTON_LEFT) {
		m_trackball.mouse(TrackBall::Button::ELeftButton, TrackBall::Modifier::ENoModifier, false, event.x, event.y);
		Mouse::instance().attach(Application::GetWindow(), false, true);
	}

	if (event.button == Event::MouseButtonEvent::BUTTON_RIGHT)
		Mouse::instance().attach(Application::GetWindow(), false, false, true);
}

void ShapeCulling::OnMouseWheel(const Event::MouseWheelEvent& event) {

}

void ShapeCulling::OnKeyDown(const Event::KeyboardEvent& event) {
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

void ShapeCulling::OnKeyUp(const Event::KeyboardEvent& event) {

}

void ShapeCulling::resize(int deltaW, int deltaH) {
	m_camera.perspective(72.0f, static_cast<float>(Application::Width) / static_cast<float>(Application::Height), 0.1f, 1000.0f);
	m_camera.orthographic(0.0f, static_cast<float>(Application::Width), static_cast<float>(Application::Height), 0.0f, -1.0f, 1.0f);
}

void ShapeCulling::renderUi(const WGPURenderPassEncoder& renderPassEncoder) {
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
	if (ImGui::Checkbox("Overview", &m_overview)) {
		//if(m_overview)
		//	m_octree->setUseOcclusionCulling(false);
		//m_octree->resetOcclusionStates(!m_overview);		
	}
	ImGui::Checkbox("Debug Tree", &m_debugTree);
	ImGui::Checkbox("Occlusion Culling", &m_useOcclusion);
	ImGui::End();	
	ImGui::Render();
	ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), renderPassEncoder);
}