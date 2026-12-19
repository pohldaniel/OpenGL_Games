#pragma once

#include <vector>
#include <engine/animation/AnimationController.h>
#include <engine/animation/AnimatedModel.h>
#include <engine/scene/AnimationNode.h>
#include <engine/octree/Batch.h>
#include <WebGPU/WgpBuffer.h>
#include "Entity.h"

class AnimatedEntity : public AnimationNode, public Entity {
public:
    static constexpr uint32_t MAX_JOINTS = 96u;
    static constexpr uint32_t MAX_ENTITIES = 256u;

    AnimatedEntity(const AnimatedModel& model);
    ~AnimatedEntity() override = default;

    void update(float dt) override;
    void fixedUpdate(float fdt) override {}

    AnimationController* getAnimationController() { return m_animationController; }

    static void InitSkinBuffer(WGPUDevice device);
    static void DestroySkinBuffer();
    static WgpBuffer& GetSkinBuffer();
    static uint32_t UploadVisibleSkinMatrices(WGPUQueue queue, const std::vector<Batch>& batches);

protected:
    AnimationController* m_animationController = nullptr;
    void OnAnimationUpdate(const float dt) override;

private:
    static WgpBuffer SkinBuffer;
    static std::vector<Matrix4f> SkinMatrices;
};