#pragma once

#include <engine/input/MouseEventListener.h>
#include <engine/input/KeyboardEventListener.h>
#include <engine/animation/AnimatedModel.h>
#include <engine/scene/AnimationNode.h>
#include <engine/scene/SceneNode.h>
#include <engine/scene/ShapeNode.h>
#include <engine/octree/Octree.h>
#include <engine/shape/Shape.h>
#include <engine/TrackBall.h>
#include <engine/Camera.h>
#include <engine/ObjModel.h>

#include <Entities/AnimatedEntity.h>
#include <Entities/Character.h>
#include <Entities/CharacterSkinned.h>

#include <States/StateMachine.h>

#include <WebGPU/WgpData.h>
#include <WebGPU/WgpBuffer.h>
#include <WebGPU/WgpModel.h>

#include <Navigation/NavigationMesh.h>
#include <Navigation/CrowdManager.h>
#include <Navigation/CrowdAgent.h>

#include <Physics/BltMousePicker.h>

#include "MovingPlatform.h"
#include "Lift.h"
#include "SplinePlatform.h"

class Navigation : public State, public MouseEventListener, public KeyboardEventListener {
	
public:

	Navigation(StateMachine& machine);
	~Navigation();

	void fixedUpdate() override;
	void update() override;
	void render() override;

	void OnDraw(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor);
	void OnPostDraw();

	void OnMouseMotion(const Event::MouseMoveEvent& event) override;
	void OnMouseWheel(const Event::MouseWheelEvent& event) override;
	void OnMouseButtonDown(const Event::MouseButtonEvent& event) override;
	void OnMouseButtonUp(const Event::MouseButtonEvent& event) override;
	void OnKeyDown(const Event::KeyboardEvent& event) override;
	void OnKeyUp(const Event::KeyboardEvent& event) override;
	void OnCleanSate() override;
	void resize(int deltaW, int deltaH) override;

private:

	void renderUi(const WGPURenderPassEncoder& renderPassEncoder);
	void createShapes();
	void createPhysics();
	void createScene();

	void spawnAgent(const Vector3f& pos);
	void spawnCube(const Vector3f& pos);
	void spawnBeta(const Vector3f& pos);

	bool m_initUi = true;
	bool m_drawUi = true;
	bool m_debugNavigation = true;
	bool m_debugTree = false;
	bool m_useCulling = true;
	float m_distance = 10.0f;
	float m_separaionWeight = 3.0f;

	Camera m_camera;
	Uniforms m_uniforms;
	TrackBall m_trackball;
	BltMousePicker m_mousePicker;

	Shape m_ground, m_cylinder, m_cube, m_cube14, m_cube17, m_marker;
	AnimatedModel m_beta;
	NavigationMesh* m_navigationMesh;
	CrowdManager* m_crowdManager;
	SceneNode* m_scene;
	Octree* m_octree;
	Frustum m_frustum;
	btCollisionObject* m_groundObject;
	std::vector<AnimatedEntity*> m_entities;

	WgpBuffer m_uniformBuffer, m_storageBuffer;
	std::vector<WgpModel> m_wgpModels;
	std::vector<Matrix4f> m_instances;
	WGPUBindGroup m_bindGroup, m_bindGroupAnimation;
};