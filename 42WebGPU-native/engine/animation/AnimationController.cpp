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
void AnimationController::fadeAndPlay(const std::string& target, float fadeInTime, float fadeBackTime) {
	const Animation& animation = AnimationManager::Get().getAnimation(target);
	float _fadeBackTime = (fadeBackTime > 0.0f) ? fadeBackTime : fadeInTime;

	bool found = false;
	for (AnimationControl& control : m_animationControls) {
		if (control.m_name == animation.m_animationName) {
			control.m_targetWeight = 1.0f;
			control.m_fadeTime = fadeInTime;
			found = true;
		}
		else {
			control.m_targetWeight = 0.0f;
			control.m_fadeTime = _fadeBackTime;
		}
	}

	if (!found) {
		AnimationState* state = addAnimationStateFront(animation, fadeInTime, 1.0f, true, 0.0f, 0.0f);
	}
}

void AnimationController::playExclusive(const std::string& name, unsigned char layer, bool looped, float fadeTime, float fadeBackTime) {
	const Animation& animation = AnimationManager::Get().getAnimation(name);
	float _fadeBackTime = (fadeBackTime >= 0.0f) ? fadeBackTime : fadeTime;
	fadeAndPlay(animation.m_animationName, fadeTime, _fadeBackTime);

	if (AnimationState* state = getAnimationState(animation.m_animationName)) {
		state->setBlendLayer(layer);
		state->setLooped(looped);
	}
}

bool AnimationController::play(const std::string& name, bool looped, float fadeInTime) {
	const Animation& animation = AnimationManager::Get().getAnimation(name);

	unsigned index;
	AnimationState* state;
	findAnimation(animation.m_animationName, index, state);

	if (!state) {
		state = m_animatable->addAnimationState(animation);

		if (!state)
			return false;
		state->setWeight(0.0f);
		state->setLooped(looped);
	}

	if (index == UINT_MAX) {

		AnimationControl newControl;
		newControl.m_name = animation.m_animationName;
		m_animationControls.push_back(newControl);
		index = m_animationControls.size() - 1;
	}
	m_animationControls[index].m_targetWeight = 1.0f;
	m_animationControls[index].m_fadeTime = fadeInTime;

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
	std::string animationName;
	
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