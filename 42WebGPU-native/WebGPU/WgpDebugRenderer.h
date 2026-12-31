#pragma once
#include <array>
#include <vector>
#include <webgpu.h>

extern "C" {
    void wgpDebugRendererInit();
    void wgpDebugRendererShutDown();
    void wgpDebugRendererOnDraw(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor);
    void wgpDebugRendererAddLine(const std::array<float, 3>& from, const std::array<float, 3>& to, const std::array<float, 4>& color);
    void wgpDebugRendererAddTriangle(const std::array<float, 3>& a, const std::array<float, 3>& b, const std::array<float, 3>& c, const std::array<float, 4>& color);
    void wgpDebugRendererAddCube(const std::array<float, 3>& min, const std::array<float, 3>& max, const std::array<float, 4>& color);
    void wgpDebugRendererAddSphere(const std::array<float, 3>& center, float radius, const std::array<float, 4>& color);
    void wgpDebugRendererAddCylinder(const std::array<float, 3>& position, float radius, float height, const std::array<float, 4>& color);
}

class WgpDebugRenderer {

    struct DebugVertex {
        float x, y, z;
        float r, g, b, a;
    };

    uint64_t m_maxLineVertices = 1000000u;
    uint64_t m_maxTriangleVertices = 1000000u;

public:

    WgpDebugRenderer();
    virtual ~WgpDebugRenderer();

    void OnDraw(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor);
    void shutDown();

    void addLine(const std::array<float, 3>& from, const std::array<float, 3>& to, const std::array<float, 4>& color);
    void addTriangle(const std::array<float, 3>& a, const std::array<float, 3>& b, const std::array<float, 3>& c, const std::array<float, 4>& color);
    void addCube(const std::array<float, 3>& min, const std::array<float, 3>& max, const std::array<float, 4>& color);
    void addSphere(const std::array<float, 3>& center, float radius, const std::array<float, 4>& color);
    void addCylinder(const std::array<float, 3>& position, float radius, float height, const std::array<float, 4>& color);

    void init();
    float(&getViewProjection())[16];
    bool isInitialized() const;

private:

    void initPipelines();
    
    bool m_initialized;

    std::vector<DebugVertex> m_lineVertices;
    std::vector<DebugVertex> m_triangleVertices;

    WGPURenderPipeline m_linePipeline;
    WGPURenderPipeline m_trianglePipeline;
    WGPUBindGroup m_bindGroup;
    WGPUBuffer m_lineBuffer;
    WGPUBuffer m_triangleBuffer;
    WGPUBuffer m_unifromBuffer;
    float m_viewProjection[16];
};