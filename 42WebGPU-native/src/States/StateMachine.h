#pragma once
#include <engine/interfaces/IStateMachine.h>

enum States {
	MENU,
	WIREFRAME,
	SPECULARITY,
	COMPUTE,
	NORMAL_MAP,
	MSDF_FONT,
	INSTANCED_CUBE,
	IMAGE_BASED_LIGHTING,
	SHADOW_MAPPING,
	SKINNED_MESH,
	COMPUTE_PARTICLE_LOGO,
	PRIMITIVE_PICKING,
	STENCIL_MASK,
	DEFFERED_RENDERING,
	VOLUME_RENDERING,
	OCCLUSION_QUERY,	
	RENDER_BUNDLES,
	NUKLEAR_UI,
	AUDIO_DECODE,
	VIDEO_DECODE,
	CUBES,
	ISOMETRIC,
	CONTROLLER,
	HDR_BLOOM,
	ABUFFER,
	COMPUTE_PARTICLE_EASING,
	PRISTINE_GRID,
	WIREFRAME_OVERLAY,
	WATER_SIMULATION,
	VOLUMETRIC_TEXTURE,
	SHAPE_CULLING,
	ANIMATION_CULLING,
	KINEMATIC_CHARACTER,
	NAVIGATION
};

class State;
class StateMachine : public IStateMachine<State> {

	friend class IStateMachine<State>;

public:

	StateMachine(const float& dt, const float& fdt);

	void fixedUpdate();
	void update();
	void render();
	void resizeState(int deltaW, int deltaH, States state);
	void popState();
	States getCurrentState();

	const float& m_fdt;
	const float& m_dt;

	static void ToggleWireframe();
	static bool& GetWireframeEnabled();
	static bool IsWireframeToggled();

private:

	static bool WireframeToggled;
	static bool WireframeEnabled;

};

class State : public IState<State> {

public:

	State(StateMachine& machine, States currentState);
	virtual ~State();

	States getCurrentState();

protected:

	StateMachine& m_machine;
	const float& m_fdt;
	const float& m_dt;

	States m_currentState;
};