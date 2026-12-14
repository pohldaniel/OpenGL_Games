#pragma once

#include <engine/input/MouseEventListener.h>
#include <engine/input/KeyboardEventListener.h>
#include <engine/octree/Octree.h>
#include <engine/scene/SceneNode.h>
#include <engine/scene/ShapeNode.h>
#include <engine/shape/Shape.h>
#include <engine/TrackBall.h>
#include <engine/Camera.h>
#include <engine/ObjModel.h>

#include <States/StateMachine.h>

#include <WebGPU/WgpData.h>
#include <WebGPU/WgpBuffer.h>
#include <WebGPU/WgpModel.h>
#include <WebGPU/WgpTexture.h>

class ShapeCulling : public State, public MouseEventListener, public KeyboardEventListener {


public:

	ShapeCulling(StateMachine& machine);
	~ShapeCulling();

	void fixedUpdate() override;
	void update() override;
	void render() override;
	
	void OnDraw(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor);
	void OnMouseMotion(const Event::MouseMoveEvent& event) override;
	void OnMouseWheel(const Event::MouseWheelEvent& event) override;
	void OnMouseButtonDown(const Event::MouseButtonEvent& event) override;
	void OnMouseButtonUp(const Event::MouseButtonEvent& event) override;
	void OnKeyDown(const Event::KeyboardEvent& event) override;
	void OnKeyUp(const Event::KeyboardEvent& event) override;
	void resize(int deltaW, int deltaH) override;

private:

	void renderUi(const WGPURenderPassEncoder& renderPassEncoder);
	void splat();

	bool m_initUi = true;
	bool m_drawUi = true;
	bool m_overview = false;

	Camera m_camera;
	Uniforms m_uniforms;
	Shape m_cube;
	TrackBall m_trackball;

	SceneNode* m_scene;
	Octree* m_octree;
	Frustum m_frustum;
	Matrix4f m_view;

	WgpBuffer m_uniformBuffer;
};