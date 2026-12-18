#include <vector>
#include <array>
#include <cstdint>
#include "WgpContext.h"

class WgpOcclusionCulling {
public:
    static constexpr uint32_t MAX_QUERIES = 1024;
    static constexpr uint32_t NUM_STAGING_FRAMES = 3;
    static constexpr float OCCLUSION_MARGIN = 0.2f;

    struct QueryItem {
        void* userData = nullptr;
        std::array<float, 3> center = { 0.0f, 0.0f, 0.0f };
        std::array<float, 3> size = { 1.0f, 1.0f, 1.0f };
    };

    using ResultCallback = void(*)(void* userData, bool visible);

    struct FrameSlot {
        WGPUBuffer readBuffer = nullptr;
        std::vector<void*> userHandles;
        uint32_t queryCount = 0;
        bool needsMap = false;
        bool mapPending = false;
        bool mapped = false;
        uint32_t generation = 0;
    };

    void init(WGPUDevice device, WGPUTextureFormat depthFormat);
    void shutdown();
    void onPostSubmit();

    void processResults(ResultCallback onResult);
    bool encodeQueries(
        WGPUCommandEncoder commandEncoder,
        WGPUQueue queue,
        WGPUTextureView depthTextureView,
        const float* viewProjection,
        const std::vector<QueryItem>& items
    );

    uint32_t getLastTestedCount() const { return m_lastTestedCount; }
    uint32_t getLastVisibleCount() const { return m_lastVisibleCount; }
    void reset() { ++m_generation; m_lastTestedCount = 0; m_lastVisibleCount = 0; }

private:

    WGPUDevice m_device = nullptr;
    WGPUQuerySet m_querySet = nullptr;
    WGPUBuffer m_resolveBuffer = nullptr;

    WGPUBuffer m_cubeVertexBuffer = nullptr;
    WGPUBuffer m_cubeIndexBuffer = nullptr;
    WGPUBuffer m_uniformBuffer = nullptr;
    WGPUBuffer m_instanceStorageBuffer = nullptr;

    WGPUBindGroupLayout m_bindGroupLayout = nullptr;
    WGPUBindGroup m_bindGroup = nullptr;
    WGPURenderPipeline m_pipeline = nullptr;

    std::array<FrameSlot, NUM_STAGING_FRAMES> m_slots;
    uint32_t m_currentSlot = 0;

    uint32_t m_lastTestedCount = 0;
    uint32_t m_lastVisibleCount = 0;
    uint32_t m_generation = 0;
};