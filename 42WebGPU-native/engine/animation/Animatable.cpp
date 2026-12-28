#include "Animatable.h"

Animatable::Animatable()
    : m_hasAnimationController(false), m_animationOrderDirty(true), m_rootBone(nullptr) {
}

void Animatable::setHasAnimationController(bool hasAnimationController) {
    m_hasAnimationController = hasAnimationController;
}

void Animatable::setAnimationRootBone(StateBone* rootBone) {
    m_rootBone = rootBone;
}

void Animatable::OnAnimationOrderChanged() {
    m_animationOrderDirty = true;
}

void Animatable::setRootBone(StateBone* rootBone) {
    m_rootBone = rootBone;
}

bool Animatable::CompareAnimationStates(const std::shared_ptr<AnimationState>& lhs, const std::shared_ptr<AnimationState>& rhs) {
    return lhs->getBlendLayer() < rhs->getBlendLayer();
}

void Animatable::updateAnimations(float dt) {
    if (m_animationOrderDirty) {
        std::sort(m_animationStates.begin(), m_animationStates.end(), CompareAnimationStates);
        m_animationOrderDirty = false;
    }

    for (auto& state : m_animationStates) {
        if (state->isEnabled()) {
            if (!m_hasAnimationController) {
                state->addTime(dt);
            }
            state->apply();
        }
    }
}

AnimationState* Animatable::addAnimationState(const Animation& animation) {

    if (!m_rootBone)
        return nullptr;
    
    if (AnimationState* existing = findAnimationState(animation))
        return existing;

    m_animationStates.push_back(std::make_shared<AnimationState>(animation, m_rootBone));
    OnAnimationOrderChanged();
    return m_animationStates.back().get();
}

AnimationState* Animatable::addAnimationStateFront(const Animation& animation) {
    if (!m_rootBone)
        return nullptr;

    AnimationState* existing = findAnimationState(animation);
    if (existing)
        return existing;

    m_animationStates.insert(m_animationStates.begin(), std::make_shared<AnimationState>(animation, m_rootBone));
    OnAnimationOrderChanged();
    return m_animationStates.front().get();
}

AnimationState* Animatable::findAnimationState(const Animation& animation) const {
    for (auto it = m_animationStates.begin(); it != m_animationStates.end(); ++it) {
        if (&(*it)->getAnimation() == &animation)
            return (*it).get();
    }
    return nullptr;
}

AnimationState* Animatable::findAnimationState(const std::string& name) const {
    AnimationState* state = nullptr;
    for (auto it = m_animationStates.begin(); it != m_animationStates.end(); ++it) {
        const Animation& animation = (*it)->getAnimation();
        if (animation.m_animationName == name) {
            return (*it).get();
        }

    }
    return state;
}

AnimationState* Animatable::getAnimationState(size_t index) const {
    return (index < m_animationStates.size()) ? m_animationStates[index].get() : nullptr;
}

void Animatable::removeAnimationState(const Animation& _animation) {
    for (auto it = m_animationStates.begin(); it != m_animationStates.end(); ++it) {
        AnimationState* state = (*it).get();
        const Animation& animation = state->getAnimation();

        if (animation.m_animationName == _animation.m_animationName) {
            m_animationStates.erase(it);
            OnAnimationOrderChanged();
            return;
        }
    }
}

void Animatable::removeAnimationState(const std::string& name) {
    for (auto it = m_animationStates.begin(); it != m_animationStates.end(); ++it) {
        AnimationState* state = (*it).get();
        const Animation& animation = state->getAnimation();

        if (animation.m_animationName == name) {
            m_animationStates.erase(it);
            OnAnimationOrderChanged();
            return;
        }
    }
}

void Animatable::removeAnimationState(const AnimationState* state) {
    for (auto it = m_animationStates.begin(); it != m_animationStates.end(); ++it) {
        if ((*it).get() == state) {
            m_animationStates.erase(it);
            OnAnimationOrderChanged();
            return;
        }
    }
}

void Animatable::removeAllAnimationStates() {
    m_animationStates.clear();
}