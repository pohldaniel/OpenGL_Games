#include <cstring>
#include <algorithm>
#include "WgpContext.h"
#include "WgpOcclusionCulling.h"

static const char* OCCLUSION_SHADER_WGSL = R"(
struct Uniforms {
    viewProjection : mat4x4<f32>
};

@group(0) @binding(0) var<uniform> uniforms : Uniforms;
@group(0) @binding(1) var<storage, read> boxMatrices : array<mat4x4<f32>>;

@vertex
fn vs_main(@location(0) position : vec3<f32>, @builtin(instance_index) instanceIdx : u32) -> @builtin(position) vec4<f32> {
    return uniforms.viewProjection * boxMatrices[instanceIdx] * vec4<f32>(position, 1.0);
}
)";

static void OnBufferMapped(WGPUMapAsyncStatus status, WGPUStringView message, void* userdata1, void* userdata2) {
    auto* slot = static_cast<WgpOcclusionCulling::FrameSlot*>(userdata1);
    slot->mapPending = false;
    if (status == WGPUMapAsyncStatus_Success) {
        slot->mapped = true;
    }
}

void WgpOcclusionCulling::init(WGPUTextureFormat depthFormat) {
    // 1. QuerySet & Resolve-Buffer (8 Bytes uint64_t pro Query)
    WGPUQuerySetDescriptor queryDesc{};
    queryDesc.type = WGPUQueryType_Occlusion;
    queryDesc.count = MAX_QUERIES;
    m_querySet = wgpuDeviceCreateQuerySet(wgpContext.device, &queryDesc);

    WGPUBufferDescriptor resolveDesc{};
    resolveDesc.size = MAX_QUERIES * sizeof(uint64_t);
    resolveDesc.usage = WGPUBufferUsage_QueryResolve | WGPUBufferUsage_CopySrc;
    m_resolveBuffer = wgpuDeviceCreateBuffer(wgpContext.device, &resolveDesc);

    for (uint32_t i = 0; i < NUM_STAGING_FRAMES; ++i) {
        WGPUBufferDescriptor readDesc{};
        readDesc.size = MAX_QUERIES * sizeof(uint64_t);
        readDesc.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
        m_slots[i].readBuffer = wgpuDeviceCreateBuffer(wgpContext.device, &readDesc);
    }

    // 2. Unit-Cube Geometrie (8 Vertices, 36 Indizes)
    const float cubeVertices[] = {
        -0.5f, -0.5f, -0.5f,  0.5f, -0.5f, -0.5f,  0.5f,  0.5f, -0.5f, -0.5f,  0.5f, -0.5f,
        -0.5f, -0.5f,  0.5f,  0.5f, -0.5f,  0.5f,  0.5f,  0.5f,  0.5f, -0.5f,  0.5f,  0.5f
    };
    const uint16_t cubeIndices[] = {
        0, 1, 2, 2, 3, 0, // Back
        4, 6, 5, 6, 4, 7, // Front
        0, 3, 7, 7, 4, 0, // Left
        1, 5, 6, 6, 2, 1, // Right
        3, 2, 6, 6, 7, 3, // Top
        0, 4, 5, 5, 1, 0  // Bottom
    };

    WGPUBufferDescriptor vbDesc{};
    vbDesc.size = sizeof(cubeVertices);
    vbDesc.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
    vbDesc.mappedAtCreation = true;
    m_cubeVertexBuffer = wgpuDeviceCreateBuffer(wgpContext.device, &vbDesc);
    std::memcpy(wgpuBufferGetMappedRange(m_cubeVertexBuffer, 0, sizeof(cubeVertices)), cubeVertices, sizeof(cubeVertices));
    wgpuBufferUnmap(m_cubeVertexBuffer);

    WGPUBufferDescriptor ibDesc{};
    ibDesc.size = sizeof(cubeIndices);
    ibDesc.usage = WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst;
    ibDesc.mappedAtCreation = true;
    m_cubeIndexBuffer = wgpuDeviceCreateBuffer(wgpContext.device, &ibDesc);
    std::memcpy(wgpuBufferGetMappedRange(m_cubeIndexBuffer, 0, sizeof(cubeIndices)), cubeIndices, sizeof(cubeIndices));
    wgpuBufferUnmap(m_cubeIndexBuffer);

    // 3. Uniform- & Storage-Buffer
    WGPUBufferDescriptor ubDesc{};
    ubDesc.size = sizeof(float) * 16;
    ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
    m_uniformBuffer = wgpuDeviceCreateBuffer(wgpContext.device, &ubDesc);

    WGPUBufferDescriptor sbDesc{};
    sbDesc.size = MAX_QUERIES * sizeof(float) * 16;
    sbDesc.usage = WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst;
    m_instanceStorageBuffer = wgpuDeviceCreateBuffer(wgpContext.device, &sbDesc);

    // 4. BindGroupLayout & BindGroup
    WGPUBindGroupLayoutEntry entries[2]{};
    entries[0].binding = 0;
    entries[0].visibility = WGPUShaderStage_Vertex;
    entries[0].buffer.type = WGPUBufferBindingType_Uniform;
    entries[0].buffer.minBindingSize = sizeof(float) * 16;

    entries[1].binding = 1;
    entries[1].visibility = WGPUShaderStage_Vertex;
    entries[1].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
    entries[1].buffer.minBindingSize = sizeof(float) * 16;

    WGPUBindGroupLayoutDescriptor bglDesc{};
    bglDesc.entryCount = 2;
    bglDesc.entries = entries;
    m_bindGroupLayout = wgpuDeviceCreateBindGroupLayout(wgpContext.device, &bglDesc);

    WGPUBindGroupEntry bgEntries[2]{};
    bgEntries[0].binding = 0;
    bgEntries[0].buffer = m_uniformBuffer;
    bgEntries[0].size = sizeof(float) * 16;

    bgEntries[1].binding = 1;
    bgEntries[1].buffer = m_instanceStorageBuffer;
    bgEntries[1].size = MAX_QUERIES * sizeof(float) * 16;

    WGPUBindGroupDescriptor bgDesc{};
    bgDesc.layout = m_bindGroupLayout;
    bgDesc.entryCount = 2;
    bgDesc.entries = bgEntries;
    m_bindGroup = wgpuDeviceCreateBindGroup(wgpContext.device, &bgDesc);

    WGPUShaderModule shaderModule = wgpCreateShaderFromString(OCCLUSION_SHADER_WGSL);

    WGPUVertexAttribute posAttr{};
    posAttr.format = WGPUVertexFormat_Float32x3;
    posAttr.offset = 0;
    posAttr.shaderLocation = 0;

    WGPUVertexBufferLayout vbLayout{};
    vbLayout.arrayStride = 3 * sizeof(float);
    vbLayout.stepMode = WGPUVertexStepMode_Vertex;
    vbLayout.attributeCount = 1;
    vbLayout.attributes = &posAttr;

    WGPUPipelineLayoutDescriptor plDesc{};
    plDesc.bindGroupLayoutCount = 1;
    plDesc.bindGroupLayouts = &m_bindGroupLayout;
    WGPUPipelineLayout pipelineLayout = wgpuDeviceCreatePipelineLayout(wgpContext.device, &plDesc);

    WGPUDepthStencilState depthState{};
    depthState.format = depthFormat;
    depthState.depthWriteEnabled = WGPUOptionalBool::WGPUOptionalBool_False;
    depthState.depthCompare = WGPUCompareFunction_LessEqual;

    WGPURenderPipelineDescriptor pipeDesc{};
    pipeDesc.layout = pipelineLayout;
    pipeDesc.vertex.module = shaderModule;
    pipeDesc.vertex.entryPoint = WGPU_STR("vs_main");
    pipeDesc.vertex.bufferCount = 1;
    pipeDesc.vertex.buffers = &vbLayout;
    pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    pipeDesc.primitive.cullMode = WGPUCullMode_Back;
    pipeDesc.depthStencil = &depthState;
    pipeDesc.multisample.count = 1;
    pipeDesc.multisample.mask = 0xFFFFFFFF;

    m_pipeline = wgpuDeviceCreateRenderPipeline(wgpContext.device, &pipeDesc);

    wgpuPipelineLayoutRelease(pipelineLayout);
    wgpuShaderModuleRelease(shaderModule);
}

void WgpOcclusionCulling::processResults(ResultCallback onResult) {
    for (uint32_t i = 0; i < NUM_STAGING_FRAMES; ++i) {
        FrameSlot& slot = m_slots[i];
        if (slot.mapped) {
            if (!slot.userHandles.empty()) {
                if (slot.generation == m_generation) {
                    const size_t count = slot.userHandles.size();
                    const auto* results = static_cast<const uint64_t*>(
                        wgpuBufferGetConstMappedRange(slot.readBuffer, 0, count * sizeof(uint64_t))
                        );

                    uint32_t visibleCount = 0;
                    if (results && onResult) {
                        for (size_t q = 0; q < count; ++q) {
                            bool isVisible = results[q] > 0;
                            if (isVisible) ++visibleCount;
                            onResult(slot.userHandles[q], isVisible);
                        }
                    }
                    m_lastTestedCount = static_cast<uint32_t>(count);
                    m_lastVisibleCount = visibleCount;
                }
                else if (onResult) {
                    for (void* handle : slot.userHandles) {
                        onResult(handle, true);
                    }
                }
            }

            wgpuBufferUnmap(slot.readBuffer);
            slot.mapped = false;
            slot.userHandles.clear();
        }
    }
}

static std::array<float, 16> MakeBoxMatrix(const std::array<float, 3>& center, const std::array<float, 3>& size) {
    return {
        size[0], 0.0f,    0.0f,    0.0f,
        0.0f,    size[1], 0.0f,    0.0f,
        0.0f,    0.0f,    size[2], 0.0f,
        center[0], center[1], center[2], 1.0f
    };
}

bool WgpOcclusionCulling::encodeQueries(
    WGPUCommandEncoder commandEncoder,
    WGPUQueue queue,
    WGPUTextureView depthTextureView,
    const float* viewProjection,
    const std::vector<QueryItem>& items) {

    if (items.empty())
        return false;

    bool foundFreeSlot = false;
    for (uint32_t i = 0; i < NUM_STAGING_FRAMES; ++i) {
        uint32_t candidateIdx = (m_currentSlot + i) % NUM_STAGING_FRAMES;
        const FrameSlot& candidate = m_slots[candidateIdx];
        if (!candidate.needsMap && !candidate.mapPending && !candidate.mapped) {
            m_currentSlot = candidateIdx;
            foundFreeSlot = true;
            break;
        }
    }

    if (!foundFreeSlot) {
        return false;
    }
    FrameSlot& slot = m_slots[m_currentSlot];
    const uint32_t count = std::min<uint32_t>(static_cast<uint32_t>(items.size()), MAX_QUERIES);
    slot.userHandles.clear();
    slot.userHandles.reserve(count);
    slot.generation = m_generation;

    std::vector<std::array<float, 16>> boxMatrices;
    boxMatrices.reserve(count);

    for (uint32_t i = 0; i < count; ++i) {
        const auto& item = items[i];
        std::array<float, 3> paddedSize = {
            item.size[0] + OCCLUSION_MARGIN,
            item.size[1] + OCCLUSION_MARGIN,
            item.size[2] + OCCLUSION_MARGIN
        };
        boxMatrices.push_back(MakeBoxMatrix(item.center, paddedSize));
        slot.userHandles.push_back(item.userData);
    }

    wgpuQueueWriteBuffer(queue, m_uniformBuffer, 0, viewProjection, sizeof(float) * 16);
    wgpuQueueWriteBuffer(queue, m_instanceStorageBuffer, 0, boxMatrices.data(), count * sizeof(float) * 16);

    WGPURenderPassDepthStencilAttachment depthAttachment{};
    depthAttachment.view = depthTextureView;
    depthAttachment.depthLoadOp = WGPULoadOp_Load;
    depthAttachment.depthStoreOp = WGPUStoreOp_Store;
    depthAttachment.depthReadOnly = false;
    depthAttachment.stencilReadOnly = true;

    WGPURenderPassDescriptor passDesc{};
    passDesc.colorAttachmentCount = 0;
    passDesc.colorAttachments = nullptr;
    passDesc.depthStencilAttachment = &depthAttachment;
    passDesc.occlusionQuerySet = m_querySet;

    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(commandEncoder, &passDesc);

    wgpuRenderPassEncoderSetPipeline(pass, m_pipeline);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, m_bindGroup, 0, nullptr);
    wgpuRenderPassEncoderSetVertexBuffer(pass, 0, m_cubeVertexBuffer, 0, 24 * sizeof(float));
    wgpuRenderPassEncoderSetIndexBuffer(pass, m_cubeIndexBuffer, WGPUIndexFormat_Uint16, 0, 36 * sizeof(uint16_t));
    for (uint32_t i = 0; i < count; ++i) {
        wgpuRenderPassEncoderBeginOcclusionQuery(pass, i);
        wgpuRenderPassEncoderDrawIndexed(pass, 36, 1, 0, 0, i);
        wgpuRenderPassEncoderEndOcclusionQuery(pass);
    }

    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
    wgpuCommandEncoderResolveQuerySet(commandEncoder, m_querySet, 0, count, m_resolveBuffer, 0);
    wgpuCommandEncoderCopyBufferToBuffer(commandEncoder, m_resolveBuffer, 0, slot.readBuffer, 0, count * sizeof(uint64_t));

    slot.queryCount = count;
    slot.needsMap = true;
    m_currentSlot = (m_currentSlot + 1) % NUM_STAGING_FRAMES;

    return true;
}

void WgpOcclusionCulling::shutdown() {
    if (m_pipeline) wgpuRenderPipelineRelease(m_pipeline);
    if (m_bindGroup) wgpuBindGroupRelease(m_bindGroup);
    if (m_bindGroupLayout) wgpuBindGroupLayoutRelease(m_bindGroupLayout);
    if (m_instanceStorageBuffer) wgpuBufferRelease(m_instanceStorageBuffer);
    if (m_uniformBuffer) wgpuBufferRelease(m_uniformBuffer);
    if (m_cubeIndexBuffer) wgpuBufferRelease(m_cubeIndexBuffer);
    if (m_cubeVertexBuffer) wgpuBufferRelease(m_cubeVertexBuffer);
    if (m_resolveBuffer) wgpuBufferRelease(m_resolveBuffer);
    if (m_querySet) wgpuQuerySetRelease(m_querySet);
    for (auto& slot : m_slots) {
        if (slot.readBuffer) wgpuBufferRelease(slot.readBuffer);
    }
}

void WgpOcclusionCulling::OnPostDraw() {
    for (uint32_t i = 0; i < NUM_STAGING_FRAMES; ++i) {
        FrameSlot& slot = m_slots[i];
        if (slot.needsMap) {
            slot.needsMap = false;
            slot.mapPending = true;

            WGPUBufferMapCallbackInfo cbInfo = {};
            cbInfo.callback = OnBufferMapped;
            cbInfo.mode = WGPUCallbackMode_AllowProcessEvents;
            cbInfo.userdata1 = &slot;

            wgpuBufferMapAsync(slot.readBuffer, WGPUMapMode_Read, 0, slot.queryCount * sizeof(uint64_t), cbInfo);
        }
    }
}