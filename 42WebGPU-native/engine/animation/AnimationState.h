#pragma once

#include <functional>
#include "Animation.h"

class StateBone {

public:
	StateBone();
	virtual ~StateBone() = default;

	virtual StateBone* findChild(const std::string& name, bool recursive) const = 0;
	virtual const Vector3f& getPosition() const = 0;
	virtual const Quaternion& getOrientation() const = 0;
	virtual const Vector3f& getScale() const = 0;
	virtual void setTransform(const Vector3f& position, const Quaternion& rotation, const Vector3f& scale) = 0;
	virtual const std::string& getName() const = 0;

	void setAnimationEnabled(bool enable);
	bool animationEnabled() const;

private:
	bool m_animationEnabled;
};

enum AnimationBlendMode {
	ABM_LERP = 0
};

struct AnimationStateTrack {

	AnimationStateTrack();
	~AnimationStateTrack();

	const AnimationTrack* m_track;
	StateBone* m_bone;
	float m_weight;
	size_t m_keyFrame;

	Vector3f m_initialPosition;
	Vector3f m_initialScale;
	Quaternion m_initialOrientation;
};

class AnimationState {

public:

	AnimationState(const Animation& animation, StateBone* startBone);
	~AnimationState();

	void setStartBone(StateBone* startBone);
	void setLooped(bool looped);
	void setWeight(float weight);
	void setBlendMode(AnimationBlendMode mode);
	void setTime(float time);
	void addTime(float dt);
	void setBlendLayer(unsigned char layer);

	const Animation& getAnimation() const;
	const AnimationBlendMode getAnimationBlendMode() const;

	bool isEnabled() const;
	bool isLooped() const;
	float getWeight() const;
	float getTime() const;
	float getLength() const;
	unsigned char getBlendLayer() const;

	void apply();
	void reset();

private:

	void applyToModel();

	std::vector<AnimationStateTrack> m_stateTracks;
	const Animation& m_animation;
	StateBone* m_startBone;
	float m_stateTime;
	unsigned char m_blendLayer;

	bool m_looped;
	float m_blendWeight;

	AnimationBlendMode m_animationBlendMode;
};
