#pragma once

#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include "AnimationState.h"

class Animatable {

    friend class AnimationController;

public:
    Animatable();
    virtual ~Animatable() = default;

    AnimationState* addAnimationState(const Animation& animation);
    AnimationState* addAnimationStateFront(const Animation& animation);

    AnimationState* findAnimationState(const Animation& animation) const;
    AnimationState* findAnimationState(const std::string& name) const;
    AnimationState* getAnimationState(size_t index) const;

    void removeAnimationState(const Animation& animation);
    void removeAnimationState(const std::string& name);
    void removeAnimationState(const AnimationState* state);
    void removeAllAnimationStates();

    void setHasAnimationController(bool hasAnimationController);
    std::vector<std::shared_ptr<AnimationState>>& animationStates();

protected:

    void updateAnimations(float dt);
    void setAnimationRootBone(StateBone* rootBone);
    void OnAnimationOrderChanged();
    void setRootBone(StateBone* rootBone);

    bool m_hasAnimationController;
    bool m_animationOrderDirty;
    std::vector<std::shared_ptr<AnimationState>> m_animationStates;

private:

    StateBone* m_rootBone;
    static bool CompareAnimationStates(const std::shared_ptr<AnimationState>& lhs, const std::shared_ptr<AnimationState>& rhs);
};
