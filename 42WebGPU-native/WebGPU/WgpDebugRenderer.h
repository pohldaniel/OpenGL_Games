#pragma once

#include <vector>
#include <webgpu.h>

class WgpDebugRenderer {

    struct DebugVertex {
        float x, y, z;
        float r, g, b, a;
    };

    uint64_t m_maxLineVertices = 1000000u;
    uint64_t m_maxTriangleVertices = 1000000u;

public:

    WgpDebugRenderer();
    ~WgpDebugRenderer();

    void OnDraw(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor);
    void shutDown();

    void init();
    float(&getViewProjection())[16];
    void toggleWireframe();

    void OnBoundingBox(const std::array<float, 3>& min, const std::array<float, 3>& max, const std::array<float, 4>& color);
    void addLine(const std::array<float, 3>& from, const std::array<float, 3>& to, const std::array<float, 4>& color);
    void addTriangle(const std::array<float, 3>& a, const std::array<float, 3>& b, const std::array<float, 3>& c, const std::array<float, 4>& color);

    static WgpDebugRenderer& Get();

private:

    void initPipelines();
    
    std::vector<DebugVertex> m_lineVertices;
    std::vector<DebugVertex> m_triangleVertices;

    WGPURenderPipeline m_linePipeline = nullptr;
    WGPURenderPipeline m_trianglePipeline = nullptr;
    WGPUBindGroup m_bindGroup = nullptr;
    WGPUBuffer m_lineBuffer = nullptr;
    WGPUBuffer m_triangleBuffer = nullptr;
    WGPUBuffer m_unifromBuffer = nullptr;
    float m_viewProjection[16];

    static WgpDebugRenderer Instance;
};