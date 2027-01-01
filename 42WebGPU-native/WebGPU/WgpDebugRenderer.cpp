#include <WebGPU/WgpContext.h>
#include "WgpDebugRenderer.h"

void wgpDebugRendererInit() {
    wgpContext.debugRenderer.init();
}

void wgpDebugRendererShutDown() {
    wgpContext.debugRenderer.shutDown();
}

void wgpDebugRendererOnDraw(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor) {
    wgpDebugRendererInit();
    wgpContext.debugRenderer.OnDraw(commandEncoder, renderPassDescriptor);
}

void wgpDebugRendererAddLine(const std::array<float, 3>& from, const std::array<float, 3>& to, const std::array<float, 4>& color) {
    wgpContext.debugRenderer.addLine(from, to, color);
}

void wgpDebugRendererAddTriangle(const std::array<float, 3>& a, const std::array<float, 3>& b, const std::array<float, 3>& c, const std::array<float, 4>& color) {
    wgpContext.debugRenderer.addTriangle(a, b, c, color);
}

void wgpDebugRendererAddCube(const std::array<float, 3>& min, const std::array<float, 3>& max, const std::array<float, 4>& color) {
    wgpContext.debugRenderer.addCube(min, max, color);
}

void wgpDebugRendererAddSphere(const std::array<float, 3>& center, float radius, const std::array<float, 4>& color) {
    wgpContext.debugRenderer.addSphere(center, radius, color);
}

void wgpDebugRendererAddCylinder(const std::array<float, 3>& position, float radius, float height, const std::array<float, 4>& color) {
    wgpContext.debugRenderer.addCylinder(position, radius, height, color);
}

WgpDebugRenderer::WgpDebugRenderer() : 
    m_initialized(false),
    m_linePipeline(nullptr),
    m_trianglePipeline(nullptr),
    m_bindGroup(nullptr),
    m_lineBuffer(nullptr),
    m_triangleBuffer(nullptr),
    m_unifromBuffer(nullptr),
    m_viewProjection{ 0.0f } {

}

WgpDebugRenderer::~WgpDebugRenderer() {
    shutDown();
}

void WgpDebugRenderer::init() {
    if (m_initialized)
        return;

    initPipelines();
    std::fill(std::begin(m_viewProjection), std::end(m_viewProjection), 0.0f);
    m_initialized = true;
}

void WgpDebugRenderer::addLine(const std::array<float, 3>& from, const std::array<float, 3>& to, const std::array<float, 4>& color) {
    m_lineVertices.push_back({ from[0], from[1], from[2], color[0], color[1], color[2], color[3] });
    m_lineVertices.push_back({ to[0], to[1], to[2], color[0], color[1], color[2], color[3] });
}

void WgpDebugRenderer::addTriangle(const std::array<float, 3>& a, const std::array<float, 3>& b, const std::array<float, 3>& c, const std::array<float, 4>& color) {
    addLine(a, b, color);
    addLine(b, c, color);
    addLine(c, a, color);
}

void WgpDebugRenderer::addCube(const std::array<float, 3>& min, const std::array<float, 3>& max, const std::array<float, 4>& color) {
    std::array<float, 3> p000 = { min[0], min[1], min[2] };
    std::array<float, 3> p100 = { max[0], min[1], min[2] };
    std::array<float, 3> p010 = { min[0], max[1], min[2] };
    std::array<float, 3> p110 = { max[0], max[1], min[2] };
    std::array<float, 3> p001 = { min[0], min[1], max[2] };
    std::array<float, 3> p101 = { max[0], min[1], max[2] };
    std::array<float, 3> p011 = { min[0], max[1], max[2] };
    std::array<float, 3> p111 = { max[0], max[1], max[2] };

    addLine(p000, p100, color); 
    addLine(p100, p101, color); 
    addLine(p101, p001, color); 
    addLine(p001, p000, color);
    addLine(p010, p110, color);
    addLine(p110, p111, color); 
    addLine(p111, p011, color); 
    addLine(p011, p010, color);
    addLine(p000, p010, color); 
    addLine(p100, p110, color); 
    addLine(p101, p111, color); 
    addLine(p001, p011, color);
}

void WgpDebugRenderer::addSphere(const std::array<float, 3>& center, float radius, const std::array<float, 4>& color) {
    constexpr float PI_ON_180 = 0.0174532925199432957f;

    auto getPoint = [&](float i, float j) -> std::array<float, 3> {
        float iRad = i * PI_ON_180;
        float jRad = j * PI_ON_180;
        float sinJ = std::sinf(jRad);
        return {
            center[0] + radius * std::sinf(iRad) * sinJ,
            center[1] + radius * std::cosf(jRad),
            center[2] + radius * std::cosf(iRad) * sinJ
        };
    };

    for (float j = 0.0f; j < 180.0f; j += 45.0f) {
        for (float i = 0.0f; i < 360.0f; i += 45.0f) {
            std::array<float, 3> p0 = getPoint(i, j);
            std::array<float, 3> p1 = getPoint(i + 45.0f, j);
            std::array<float, 3> p2 = getPoint(i, j + 45.0f);
            std::array<float, 3> p3 = getPoint(i + 45.0f, j + 45.0f);

            addLine(p0, p1, color);
            addLine(p2, p3, color);
            addLine(p0, p2, color);
            addLine(p1, p3, color);
        }
    }
}

void WgpDebugRenderer::addCylinder(const std::array<float, 3>& position, float radius, float height, const std::array<float, 4>& color) {
    constexpr float PI_ON_180 = 0.0174532925199432957f;

    for (float i = 0.0f; i < 360.0f; i += 45.0f) {
        const float theta1 = i * PI_ON_180;
        const float theta2 = (i + 45.0f) * PI_ON_180;

        const float x1 = position[0] + radius * std::sinf(theta1);
        const float z1 = position[2] + radius * std::cosf(theta1);
        const float x2 = position[0] + radius * std::sinf(theta2);
        const float z2 = position[2] + radius * std::cosf(theta2);

        addLine({ x1, position[1], z1 }, { x2, position[1], z2 }, color);
        addLine({ x1, position[1] + height, z1 }, { x2, position[1] + height, z2 }, color);
    }

    addLine({ position[0] + radius, position[1], position[2] }, { position[0] + radius, position[1] + height, position[2] }, color);
    addLine({ position[0] - radius, position[1], position[2] }, { position[0] - radius, position[1] + height, position[2] }, color);
    addLine({ position[0], position[1], position[2] + radius }, { position[0], position[1] + height, position[2] + radius }, color);
    addLine({ position[0], position[1], position[2] - radius }, { position[0], position[1] + height, position[2] - radius }, color);
}

void WgpDebugRenderer::OnDraw(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor) {

    wgpuQueueWriteBuffer(wgpContext.queue, m_unifromBuffer, 0u, m_viewProjection, 64u);

    WGPURenderPassColorAttachment renderPassColorAttachment = renderPassDescriptor.colorAttachments[0];
    renderPassColorAttachment.loadOp = WGPULoadOp::WGPULoadOp_Load;

    WGPURenderPassDescriptor rndrPssDscrptor = renderPassDescriptor;
    rndrPssDscrptor.colorAttachments = &renderPassColorAttachment;

    WGPURenderPassDepthStencilAttachment depthStencilAttachment = {};
    if (renderPassDescriptor.depthStencilAttachment != nullptr) {
        depthStencilAttachment = *renderPassDescriptor.depthStencilAttachment;
        depthStencilAttachment.depthLoadOp = WGPULoadOp::WGPULoadOp_Load;
        depthStencilAttachment.depthStoreOp = WGPUStoreOp::WGPUStoreOp_Store;
        rndrPssDscrptor.depthStencilAttachment = &depthStencilAttachment;
    }

    WGPURenderPassEncoder renderPassEncoder = wgpuCommandEncoderBeginRenderPass(commandEncoder, &rndrPssDscrptor);

    if (!m_lineVertices.empty()) {       
        uint64_t writeSize = m_lineVertices.size() * sizeof(DebugVertex);
        wgpuQueueWriteBuffer(wgpContext.queue, m_lineBuffer, 0, m_lineVertices.data(), writeSize);

        wgpuRenderPassEncoderSetPipeline(renderPassEncoder, m_linePipeline);
        wgpuRenderPassEncoderSetBindGroup(renderPassEncoder, 0, m_bindGroup, 0, NULL);
        wgpuRenderPassEncoderSetVertexBuffer(renderPassEncoder, 0, m_lineBuffer, 0, writeSize);
        wgpuRenderPassEncoderDraw(renderPassEncoder, (uint32_t)m_lineVertices.size(), 1, 0, 0);

    }

    if (!m_triangleVertices.empty()) {
        uint64_t writeSize = m_triangleVertices.size() * sizeof(DebugVertex);
        wgpuQueueWriteBuffer(wgpContext.queue, m_triangleBuffer, 0, m_triangleVertices.data(), writeSize);

        wgpuRenderPassEncoderSetPipeline(renderPassEncoder, m_trianglePipeline);
        wgpuRenderPassEncoderSetBindGroup(renderPassEncoder, 0, m_bindGroup, 0, NULL);
        wgpuRenderPassEncoderSetVertexBuffer(renderPassEncoder, 0, m_triangleBuffer, 0, writeSize);
        wgpuRenderPassEncoderDraw(renderPassEncoder, (uint32_t)m_triangleVertices.size(), 1, 0, 0);
    }
    wgpuRenderPassEncoderEnd(renderPassEncoder);
    wgpuRenderPassEncoderRelease(renderPassEncoder);

    m_lineVertices.clear();
    m_triangleVertices.clear();
}

void WgpDebugRenderer::shutDown() {
    m_lineVertices.clear();
    m_lineVertices.shrink_to_fit();
    m_triangleVertices.clear();
    m_triangleVertices.shrink_to_fit();

    if (m_lineBuffer) {
        wgpuBufferDestroy(m_lineBuffer);
        wgpuBufferRelease(m_lineBuffer);
        m_lineBuffer = NULL;
    }

    if (m_triangleBuffer) {
        wgpuBufferDestroy(m_triangleBuffer);
        wgpuBufferRelease(m_triangleBuffer);
        m_triangleBuffer = NULL;
    }

    if (m_unifromBuffer) {
        wgpuBufferDestroy(m_unifromBuffer);
        wgpuBufferRelease(m_unifromBuffer);
        m_unifromBuffer = NULL;
    }

    if (m_bindGroup) {
        wgpuBindGroupRelease(m_bindGroup);
        m_bindGroup = NULL;
    }

    if (m_linePipeline) {
        wgpuRenderPipelineRelease(m_linePipeline);
        m_linePipeline = NULL;
    }

    if (m_trianglePipeline) {
        wgpuRenderPipelineRelease(m_trianglePipeline);
        m_trianglePipeline = NULL;
    }
    m_initialized = false;
}

void WgpDebugRenderer::initPipelines() {

    WGPUBufferDescriptor lineDescriptor = {};
    lineDescriptor.label = WGPU_STR("DebugDrawer Line Vertex Buffer");
    lineDescriptor.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
    lineDescriptor.size = m_maxLineVertices * sizeof(DebugVertex);
    lineDescriptor.mappedAtCreation = false;
    m_lineBuffer = wgpuDeviceCreateBuffer(wgpContext.device, &lineDescriptor);

    WGPUBufferDescriptor triangleDesc = {};
    triangleDesc.label = WGPU_STR("DebugDrawer Triangle Vertex Buffer");
    triangleDesc.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
    triangleDesc.size = m_maxTriangleVertices * sizeof(DebugVertex);
    triangleDesc.mappedAtCreation = false;
    m_triangleBuffer = wgpuDeviceCreateBuffer(wgpContext.device, &triangleDesc);

    std::vector<WGPUVertexAttribute> vertexAttribute = std::vector<WGPUVertexAttribute>(2);

    vertexAttribute[0].shaderLocation = 0u;
    vertexAttribute[0].format = WGPUVertexFormat::WGPUVertexFormat_Float32x3;
    vertexAttribute[0].offset = 0u;

    vertexAttribute[1].shaderLocation = 1u;
    vertexAttribute[1].format = WGPUVertexFormat::WGPUVertexFormat_Float32x4;
    vertexAttribute[1].offset = 3 * sizeof(float);

    WGPUVertexBufferLayout vertexBufferLayout = {};
    vertexBufferLayout.attributeCount = (uint32_t)vertexAttribute.size();
    vertexBufferLayout.attributes = vertexAttribute.data();
    vertexBufferLayout.arrayStride = 28u;
    vertexBufferLayout.stepMode = WGPUVertexStepMode::WGPUVertexStepMode_Vertex;

    WGPUShaderModule shaderModule = wgpCreateShaderFromFile("res/shader/physics_debug.wgsl");

    WGPUBindGroupLayoutEntry bindGroupLayoutEntry = {};
    bindGroupLayoutEntry.binding = 0;
    bindGroupLayoutEntry.visibility = WGPUShaderStage_Vertex;
    bindGroupLayoutEntry.buffer.type = WGPUBufferBindingType_Uniform;

    WGPUBindGroupLayoutDescriptor bindGroupLayoutDescriptor = {};
    bindGroupLayoutDescriptor.entryCount = 1;
    bindGroupLayoutDescriptor.entries = &bindGroupLayoutEntry;
    WGPUBindGroupLayout bindGroupLayout = wgpuDeviceCreateBindGroupLayout(wgpContext.device, &bindGroupLayoutDescriptor);

    WGPUPipelineLayoutDescriptor pipelineLayoutDescriptor = {};
    pipelineLayoutDescriptor.bindGroupLayoutCount = 1;
    pipelineLayoutDescriptor.bindGroupLayouts = &bindGroupLayout;
    WGPUPipelineLayout pipelineLayout = wgpuDeviceCreatePipelineLayout(wgpContext.device, &pipelineLayoutDescriptor);

    WGPUVertexState vertexState = {};
    vertexState.module = shaderModule;
    vertexState.entryPoint = WGPU_STR("vs_main");
    vertexState.bufferCount = 1u;
    vertexState.buffers = &vertexBufferLayout;

    WGPUBlendState blendState = {};
    blendState.color.srcFactor = WGPUBlendFactor_SrcAlpha;
    blendState.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
    blendState.color.operation = WGPUBlendOperation_Add;
    blendState.alpha.srcFactor = WGPUBlendFactor_One;
    blendState.alpha.dstFactor = WGPUBlendFactor_Zero;
    blendState.alpha.operation = WGPUBlendOperation_Add;

    WGPUColorTargetState colorTargetState = {};
    colorTargetState.format = wgpContext.colorFormat;
    colorTargetState.blend = &blendState;
    colorTargetState.writeMask = WGPUColorWriteMask_All;

    WGPUFragmentState fragmentState = {};
    fragmentState.module = shaderModule;
    fragmentState.entryPoint = WGPU_STR("fs_main");
    fragmentState.targetCount = 1u;
    fragmentState.targets = &colorTargetState;

    WGPUDepthStencilState depthStencilState = {};
    depthStencilState.nextInChain = NULL;
    depthStencilState.format = wgpContext.depthFormat;
    depthStencilState.depthWriteEnabled = WGPUOptionalBool::WGPUOptionalBool_False;
    depthStencilState.depthCompare = WGPUCompareFunction::WGPUCompareFunction_Less;

    depthStencilState.stencilFront.compare = WGPUCompareFunction::WGPUCompareFunction_Always;
    depthStencilState.stencilFront.failOp = WGPUStencilOperation::WGPUStencilOperation_Keep;
    depthStencilState.stencilFront.depthFailOp = WGPUStencilOperation::WGPUStencilOperation_Keep;
    depthStencilState.stencilFront.passOp = WGPUStencilOperation::WGPUStencilOperation_Keep;
    depthStencilState.stencilBack.compare = WGPUCompareFunction::WGPUCompareFunction_Always;
    depthStencilState.stencilBack.failOp = WGPUStencilOperation::WGPUStencilOperation_Keep;
    depthStencilState.stencilBack.depthFailOp = WGPUStencilOperation::WGPUStencilOperation_Keep;
    depthStencilState.stencilBack.passOp = WGPUStencilOperation::WGPUStencilOperation_Keep;
    depthStencilState.stencilReadMask = 0u;
    depthStencilState.stencilWriteMask = 0u;
    depthStencilState.depthBias = 0;
    depthStencilState.depthBiasSlopeScale = 0.0f;
    depthStencilState.depthBiasClamp = 0.0f;

    WGPURenderPipelineDescriptor renderPipelineDescriptor = {};
    renderPipelineDescriptor.layout = pipelineLayout;
    renderPipelineDescriptor.vertex = vertexState;
    renderPipelineDescriptor.fragment = &fragmentState;
    renderPipelineDescriptor.depthStencil = &depthStencilState;
    renderPipelineDescriptor.multisample.count = 1u;
    renderPipelineDescriptor.multisample.mask = ~0u;
    renderPipelineDescriptor.multisample.alphaToCoverageEnabled = WGPUOptionalBool::WGPUOptionalBool_False;
    renderPipelineDescriptor.primitive.stripIndexFormat = WGPUIndexFormat_Undefined;
    renderPipelineDescriptor.primitive.cullMode = WGPUCullMode_None;

    renderPipelineDescriptor.primitive.topology = WGPUPrimitiveTopology_LineList;
    m_linePipeline = wgpuDeviceCreateRenderPipeline(wgpContext.device, &renderPipelineDescriptor);

    renderPipelineDescriptor.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    m_trianglePipeline = wgpuDeviceCreateRenderPipeline(wgpContext.device, &renderPipelineDescriptor);

    WGPUBufferDescriptor bufferDesc = {};
    bufferDesc.label = WGPU_STR("uniform_buf");
    bufferDesc.size = 16u * sizeof(float);;
    bufferDesc.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Uniform;
    bufferDesc.mappedAtCreation = false;

    m_unifromBuffer = wgpuDeviceCreateBuffer(wgpContext.device, &bufferDesc);

    std::vector<WGPUBindGroupEntry> bindGroupEntries(1);
    bindGroupEntries[0].binding = 0u;
    bindGroupEntries[0].buffer = m_unifromBuffer;
    bindGroupEntries[0].offset = 0u;
    bindGroupEntries[0].size = 16u * sizeof(float);

    WGPUBindGroupDescriptor bindGroupDesc = {};
    bindGroupDesc.layout = bindGroupLayout;
    bindGroupDesc.entryCount = (uint32_t)bindGroupEntries.size();
    bindGroupDesc.entries = bindGroupEntries.data();

    m_bindGroup = wgpuDeviceCreateBindGroup(wgpContext.device, &bindGroupDesc);

    wgpuBindGroupLayoutRelease(bindGroupLayout);
    wgpuPipelineLayoutRelease(pipelineLayout);
    wgpuShaderModuleRelease(shaderModule);
}

float(&WgpDebugRenderer::getViewProjection())[16]{
    return m_viewProjection;
}

bool WgpDebugRenderer::isInitialized() const {
    return m_initialized;
}