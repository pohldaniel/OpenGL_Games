#include "../scene/AnimationNode.h"
#include "AnimatedModel.h"
#include "AnimationController.h"

AnimationController::AnimationController(Animatable* animatable) : m_animatable(animatable) {
	if(animatable)
		m_animatable->m_hasAnimationController = true;
}

AnimationController::~AnimationController() {

}

void AnimationController::update(float dt) {

	for (unsigned i = 0; i < m_animationControls.size();) {
		AnimationControl& ctrl = m_animationControls[i];
		AnimationState* state = getAnimationState(ctrl.m_name);

		bool remove = false;

		if (!state) {
			remove = true;
		}else {
			if (ctrl.m_speed != 0.0f) {

				state->addTime(ctrl.m_speed * dt);
			}

			float targetWeight = ctrl.m_targetWeight;
			float fadeTime = ctrl.m_fadeTime;
			float fadeTimeOffset = ctrl.m_fadeTimeOffset;

			// If non-looped animation at the end, activate autofade as applicable
			if (!state->isLooped() && state->getTime() >= state->getLength() && ctrl.m_autoFadeTime > 0.0f) {
				targetWeight = 0.0f;
				fadeTime = ctrl.m_autoFadeTime;
			}

			// Process weight fade
			float currentWeight = state->getWeight();

			if (currentWeight != targetWeight) {
				if (fadeTime > 0.0f) {

					if (ctrl.m_weightOffset > 0.0f) {
						float weightDelta = 1.0f / fadeTimeOffset * dt;
						ctrl.m_weightOffset -= weightDelta;
					}else {
						float weightDelta = 1.0f / fadeTime * dt;
						if (ctrl.m_invertWeight) {

							if (currentWeight > targetWeight)
								currentWeight = std::max(currentWeight - weightDelta, targetWeight);
							else if (currentWeight < targetWeight)
								currentWeight = std::min(currentWeight + weightDelta, targetWeight);
							state->setWeight(currentWeight);
						}else {
							if (currentWeight < targetWeight)
								currentWeight = std::min(currentWeight + weightDelta, targetWeight);
							else if (currentWeight > targetWeight)
								currentWeight = std::max(currentWeight - weightDelta, targetWeight);
							state->setWeight(ctrl.m_invertWeight ? 1.0f - currentWeight : currentWeight);
						}
					}
				}else
					state->setWeight(targetWeight);
			}
			// Remove if weight zero and target weight zero
			if (state->getWeight() == 0.0f && (targetWeight == 0.0f || fadeTime == 0.0f) && ctrl.m_removeOnCompletion) {
				remove = true;
			}
		}
		if (remove) {
			if (state)
				removeAnimationState(state);
			m_animationControls.erase(m_animationControls.begin() + i);
		}
		else
			++i;
	}
}

//fades from the current Animmation to the target with fadetime uses fadeOut for fading back
bool AnimationController::fadeAndPlay(const std::string& target, float fadeInTime, float fadeBackTime) {
	float _fadeBackTime = (fadeBackTime > 0.0f) ? fadeBackTime : fadeInTime;
	return playInternal(target, 0, true, fadeInTime, _fadeBackTime, true);
}

bool AnimationController::play(const std::string& name, unsigned char layer, bool looped, float fadeInTime) {
	return playInternal(name, layer, looped, fadeInTime, fadeInTime, false);
}

bool AnimationController::playExclusive(const std::string& name, unsigned char layer, bool looped, float fadeTime, float fadeBackTime) {
	float _fadeBackTime = (fadeBackTime >= 0.0f) ? fadeBackTime : fadeTime;
	return playInternal(name, layer, looped, fadeTime, _fadeBackTime, true);
}

bool AnimationController::playInternal(const std::string& name, unsigned char layer, bool looped, float fadeInTime, float fadeBackTime, bool exclusive) {
	if (name.empty())
		return false;

	const Animation& animation = AnimationManager::Get().getAnimation(name);

	bool found = false;
	for (AnimationControl& control : m_animationControls) {
		AnimationState* state = getAnimationState(control.m_name);
		if (!state)
			continue;

		if (control.m_name == animation.m_animationName) {
			state->setBlendLayer(layer);
			state->setLooped(looped);
			control.m_targetWeight = 1.0f;
			control.m_fadeTime = fadeInTime;
			found = true;
		}else if (exclusive && state->getBlendLayer() == layer) {
			control.m_targetWeight = 0.0f;
			control.m_fadeTime = fadeBackTime;
		}
	}

	if (!found) {
		AnimationState* state = m_animatable->addAnimationState(animation);
		if (!state)
			return false;

		state->setBlendLayer(layer);
		state->setLooped(looped);
		state->setWeight(fadeInTime > 0.0f ? 0.0f : 1.0f);

		AnimationControl newControl;
		newControl.m_name = animation.m_animationName;
		newControl.m_targetWeight = 1.0f;
		newControl.m_fadeTime = fadeInTime;
		m_animationControls.push_back(newControl);
	}

	return true;
}

void AnimationController::stopLayer(unsigned char layer, float fadeOutTime) {

	for (std::vector<AnimationControl>::iterator i = m_animationControls.begin(); i != m_animationControls.end(); ++i) {
		AnimationState* state = getAnimationState(i->m_name);

		if (state && state->getBlendLayer() == layer) {
			i->m_targetWeight = 0.0f;
			i->m_fadeTime = fadeOutTime;
		}
	}
}

void AnimationController::setTime(const std::string& name, float time) {
	unsigned index;
	AnimationState* state;
	findAnimation(name, index, state);
	if (index == UINT_MAX || !state)
		return;

	time = Math::Clamp(time, 0.0f, state->getLength());
	state->setTime(time);
}

float AnimationController::getTime(const std::string& name) const {
	AnimationState* state = getAnimationState(name);
	return state ? state->getTime() : 0.0f;
}

bool AnimationController::isAtEnd(const std::string& name) const {
	unsigned index;
	AnimationState* state;
	findAnimation(name, index, state);

	if (index == UINT_MAX || !state)
		return false;
	else
		return state->getTime() >= state->getLength();
}

AnimationState* AnimationController::addAnimationStateFront(const Animation& animation, float fadeTime, float targetWeight, bool invertWeight, float weightOffset, float fadeTimeOffset) {
	
	AnimationControl newControl;
	newControl.m_name = animation.m_animationName;
	newControl.m_invertWeight = invertWeight;
	newControl.m_weightOffset = weightOffset;
	newControl.m_fadeTimeOffset = fadeTimeOffset;
	newControl.m_targetWeight = targetWeight;
	newControl.m_fadeTime = fadeTime;

	if (!getAnimationState(newControl.m_name))
		m_animationControls.insert(m_animationControls.begin(), newControl);

	if (m_animatable) {
		AnimationState* state = m_animatable->addAnimationStateFront(animation);
		state->setLooped(true);
		if (invertWeight) {
			state->setWeight(0.0f);			
		}
		return state;
	}

	return nullptr;
}

AnimationState* AnimationController::getAnimationState(const std::string& name) const {
	if (m_animatable)
		return m_animatable->findAnimationState(name);

	return nullptr;
}

void AnimationController::removeAnimationState(AnimationState* state) {
	if (!state)
		return;

	if (m_animatable) {
		m_animatable->removeAnimationState(state);
		return;
	}
}

void AnimationController::findAnimation(const std::string& name, unsigned& index, AnimationState*& state) const {
	state = getAnimationState(name);
	
	index = UINT_MAX;
	for (unsigned i = 0; i < m_animationControls.size(); ++i) {
		if (m_animationControls[i].m_name == name) {
			index = i;
			break;
		}
	}
}

void AnimationController::setAnimatable(Animatable* animatable) {
	m_animatable = animatable;
	if (m_animatable)
		m_animatable->m_hasAnimationController = true;
}

Animatable* AnimationController::getAnimatable() {
	return m_animatable;
}
///////////////////////////////////////////////////////////////////////////////////////////////
AnimationManager AnimationManager::Instance;

Animation& AnimationManager::getAnimation(const std::string& name) {
	return m_animations[name];
}

bool AnimationManager::containsAnimation(const std::string& name) {
	return m_animations.count(name) == 1;
}

void AnimationManager::removeAnimation(const std::string& name) {
	if (containsAnimation(name)) {
		m_animations.erase(name);
	}
}

AnimationManager& AnimationManager::Get() {
	return Instance;
}

void AnimationManager::clear() {
	m_animations.clear();
}