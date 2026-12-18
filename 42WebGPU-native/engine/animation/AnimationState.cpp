#include "AnimationState.h"

StateBone::StateBone() : m_animationEnabled(true) {

}

bool StateBone::animationEnabled() const {
	return m_animationEnabled;
}

void StateBone::setAnimationEnabled(bool enable) {
	m_animationEnabled = enable;
}

AnimationStateTrack::AnimationStateTrack() : m_track(nullptr), m_bone(nullptr), m_weight(1.0f), m_keyFrame(0u) {

}

AnimationStateTrack::~AnimationStateTrack() {

}

AnimationState::AnimationState(const Animation& animation, StateBone* startBone) :
	m_animation(animation),
	m_startBone(startBone),
	m_stateTime(0.0f),
	m_blendLayer(0),
	m_looped(false),
	m_blendWeight(1.0f),
	m_animationBlendMode(AnimationBlendMode::ABM_LERP) {
	setStartBone(m_startBone);
}

AnimationState::~AnimationState() {

}

void AnimationState::setStartBone(StateBone* startBone) {
	if (!startBone)
		startBone = m_startBone;

	if (!m_stateTracks.empty())
		return;

	m_startBone = startBone;

	const std::map<std::string, AnimationTrack>& tracks = m_animation.getTracks();
	m_stateTracks.clear();

	for (auto it = tracks.begin(); it != tracks.end(); ++it) {
		if (it->second.m_keyFrames.empty())
			continue;

		AnimationStateTrack stateTrack;
		stateTrack.m_track = &it->second;

		const std::string& name = it->second.m_name;
		if (name == m_startBone->getName()) {
			stateTrack.m_bone = m_startBone;
		}
		else {
			stateTrack.m_bone = m_startBone->findChild(name, true);
		}

		stateTrack.m_initialPosition = it->second.m_keyFrames[0].m_position;
		stateTrack.m_initialScale = it->second.m_keyFrames[0].m_scale;
		stateTrack.m_initialOrientation = it->second.m_keyFrames[0].m_rotation;

		if (stateTrack.m_bone)
			m_stateTracks.push_back(stateTrack);
	}
}

void AnimationState::setLooped(bool looped) {
	m_looped = looped;
}

void AnimationState::setWeight(float weight) {
	weight = Math::Clamp(weight, 0.0f, 1.0f);
	if (weight != m_blendWeight) {
		m_blendWeight = weight;
	}
}

void AnimationState::setTime(float time) {
	time = Math::Clamp(time, 0.0f, m_animation.getLength());
	if (time != m_stateTime) {
		m_stateTime = time;
	}
}

void AnimationState::addTime(float dt) {
	float length = m_animation.getLength();

	if (dt == 0.0f || length == 0.0f)
		return;

	float oldTime = m_stateTime;
	float newTime = oldTime + dt;
	if (m_looped) {
		while (newTime >= length)
			newTime -= length;
		while (newTime < 0.0f)
			newTime += length;
	}

	setTime(newTime);
}

void AnimationState::setBlendLayer(unsigned char layer) {
	if (layer != m_blendLayer) {
		m_blendLayer = layer;
	}
}

float AnimationState::getLength() const {
	return m_animation.getLength();
}

void AnimationState::apply() {
	applyToModel();		
}

void AnimationState::reset() {
	for (auto it = m_stateTracks.begin(); it != m_stateTracks.end(); ++it) {
		AnimationStateTrack& stateTrack = *it;
		stateTrack.m_keyFrame = 0u;
		stateTrack.m_weight = 1.0f;
	}
	m_stateTime = 0.0f;
}

void AnimationState::applyToModel() {
	for (auto it = m_stateTracks.begin(); it != m_stateTracks.end(); ++it) {
		AnimationStateTrack& stateTrack = *it;

		const AnimationTrack* track = stateTrack.m_track;
		float finalWeight = m_blendWeight * stateTrack.m_weight;

		StateBone* bone = stateTrack.m_bone;

		if (Math::Equals(finalWeight, 0.0f) || !bone->animationEnabled())
			continue;

		track->findKeyFrameIndex(m_stateTime, stateTrack.m_keyFrame);

		size_t nextFrame = stateTrack.m_keyFrame + 1;
		bool interpolate = true;

		if (nextFrame >= track->m_keyFrames.size()) {
			if (m_looped) {
				nextFrame = 0u;
			}else {
				nextFrame = stateTrack.m_keyFrame;
				interpolate = false;
			}
		}

		Vector3f newPosition = bone->getPosition();
		Quaternion newRotation = bone->getOrientation();
		Vector3f newScale = bone->getScale();

		const AnimationKeyFrame& keyFrame = track->m_keyFrames[stateTrack.m_keyFrame];
		const AnimationKeyFrame& nextKeyFrame = track->m_keyFrames[nextFrame];

		float timeInterval = nextKeyFrame.m_time - keyFrame.m_time;

		if (timeInterval < 0.0f)
			timeInterval += m_animation.getLength();

		float t = timeInterval > 0.0f ? (m_stateTime - keyFrame.m_time) / timeInterval : 1.0f;

		if (track->m_channelMask & CHANNEL_POSITION)
			newPosition = Math::Lerp(keyFrame.m_position, nextKeyFrame.m_position, t);
		if (track->m_channelMask & CHANNEL_ROTATION)
			newRotation = Quaternion::SLerp(keyFrame.m_rotation, nextKeyFrame.m_rotation, t);
		if (track->m_channelMask & CHANNEL_SCALE)
			newScale = Math::Lerp(keyFrame.m_scale, nextKeyFrame.m_scale, t);

		if (finalWeight < 1.0f) {
			if (track->m_channelMask & CHANNEL_POSITION)
				newPosition = Math::Lerp(bone->getPosition(), newPosition, finalWeight);
			if (track->m_channelMask & CHANNEL_ROTATION)
				newRotation = Quaternion::SLerp(bone->getOrientation(), newRotation, finalWeight);
			if (track->m_channelMask & CHANNEL_SCALE)
				newScale = Math::Lerp(bone->getScale(), newScale, finalWeight);
		}
		bone->setTransform(newPosition, newRotation, newScale);		
	}
}

void AnimationState::setBlendMode(AnimationBlendMode mode) {
	m_animationBlendMode = mode;
}

const AnimationBlendMode AnimationState::getAnimationBlendMode() const {
	return m_animationBlendMode;
}

const Animation& AnimationState::getAnimation() const {
	return m_animation;
}

bool AnimationState::isEnabled() const {
	return m_blendWeight > 0.0f;
}

bool AnimationState::isLooped() const {
	return m_looped;
}

float AnimationState::getWeight() const {
	return m_blendWeight;
}

float AnimationState::getTime() const {
	return m_stateTime;
}

unsigned char AnimationState::getBlendLayer() const {
	return m_blendLayer;
}