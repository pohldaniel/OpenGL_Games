#include "AnimatedEntity.h"

WgpBuffer AnimatedEntity::SkinBuffer;
std::vector<Matrix4f> AnimatedEntity::SkinMatrices;

AnimatedEntity::AnimatedEntity(const AnimatedModel& model) : AnimationNode(model) {
    m_animationController = new AnimationController(this);
}

void AnimatedEntity::update(const float dt) {
    AnimationNode::update(dt);
}

void AnimatedEntity::OnAnimationUpdate(const float dt) {
     m_animationController->update(dt);
}

void AnimatedEntity::InitSkinBuffer(WGPUDevice device) {
    if (SkinMatrices.empty()) {
        SkinBuffer.createBuffer(MAX_ENTITIES * MAX_JOINTS * sizeof(Matrix4f), WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst);
        SkinMatrices.reserve(MAX_ENTITIES * MAX_JOINTS);
    }
}

void AnimatedEntity::DestroySkinBuffer() {
    SkinBuffer.cleanup();
    SkinMatrices.clear();
    SkinMatrices.shrink_to_fit();
}

WgpBuffer& AnimatedEntity::GetSkinBuffer() { 
    return SkinBuffer; 
}

uint32_t AnimatedEntity::UploadVisibleSkinMatrices(WGPUQueue queue, const std::vector<Batch>& batches) {
    SkinMatrices.clear();
    uint32_t count = 0;

    for (const Batch& batch : batches) {
        if (auto* entity = dynamic_cast<AnimatedEntity*>(batch.octreeNode)) {
            if (count >= MAX_ENTITIES) break;

            const Matrix4f* matrices = entity->getSkinMatrices();
            const uint32_t numBones = entity->getNumBones();
            const uint32_t copyCount = std::min<uint32_t>(numBones, MAX_JOINTS);

            if (matrices && copyCount > 0) {
                SkinMatrices.insert(SkinMatrices.end(), matrices, matrices + copyCount);
            }

            // Auf exakt MAX_JOINTS (96) auffüllen, damit der Offset (instanceIdx * 96) im Shader immer stimmt
            if (copyCount < MAX_JOINTS) {
                SkinMatrices.resize(SkinMatrices.size() + (MAX_JOINTS - copyCount), Matrix4f::IDENTITY);
            }

            ++count;
        }
    }

    if (count > 0) {
        wgpuQueueWriteBuffer(
            queue,
            SkinBuffer.getBuffer(),
            0u,
            SkinMatrices.data(),
            SkinMatrices.size() * sizeof(Matrix4f)
        );
    }

    return count;
}