#pragma once

#include <vector>
#include <string>
#include <functional>
#include <fstream>
#include <webgpu.h>
#ifdef WEBGPU_NATIVE
	#include <wgpu.h>
#endif
#include "WgpUtils.h"
#include "WgpDebugRenderer.h"

#define WGPU_STR(str) { str, sizeof(str) - 1 }
#define STRVIEW(str) WGPUStringView{ str, sizeof(str) - 1 }

enum VertexLayoutSlot {
	VL_NONE,
	VL_P,
	VL_PT,
	VL_PN,
	VL_PC,
	VL_PNC,
	VL_PTN,
	VL_PTNC,
	VL_PTNTB,
	VL_PTNWJ,
	VL_BATCH,
	VL_0,
	VL_1,
	VL_2
};

struct WgpContext;
extern WgpContext wgpContext;
extern std::unordered_map<VertexLayoutSlot, std::vector<WGPUVertexAttribute>> wgpVertexAttributes;
extern std::unordered_map<VertexLayoutSlot, std::vector<WGPUVertexBufferLayout>> wgpVertexBufferLayouts;

extern "C" {
	void wgpInit(void* window, uint32_t width, uint32_t height);
	bool wgpCreateDevice(void* window);
	void wgpLogAdapterProperties(WGPUAdapter adapter);

	WGPUBuffer wgpCreateEmptyBuffer(uint32_t size, WGPUBufferUsage bufferUsage, bool mappedAtCreation = false);
	WGPUBuffer wgpCreateBuffer(const void* data, uint32_t size, WGPUBufferUsage bufferUsage);
	WGPUTexture wgpCreateTexture(uint32_t width, uint32_t height, uint32_t depth, WGPUTextureUsage textureUsage, WGPUTextureFormat textureFormat, uint32_t mipLevelCount = 1u, uint32_t sampleCount = 1u, WGPUTextureFormat viewFormat = WGPUTextureFormat_Undefined);
	WGPUTextureView wgpCreateTextureView(const WGPUTexture& texture, WGPUTextureAspect aspect, bool isArray = false);
	WGPUSampler wgpCreateSampler(WGPUFilterMode filterMode = WGPUFilterMode_Linear, WGPUAddressMode addressMode = WGPUAddressMode_ClampToEdge, uint16_t maxAnisotropy = 1u, WGPUMipmapFilterMode mipmapFilterMode = WGPUMipmapFilterMode_Undefined, WGPUCompareFunction compareFunction = WGPUCompareFunction_Undefined);
	WGPUSampler wgpCreateSamplerExt(const WGPUSamplerDescriptor& samplerDescriptor);
	WGPUShaderModule wgpCreateShaderFromFile(const std::string& path);
	WGPUShaderModule wgpCreateShaderFromString(const std::string& strng);
	
	void wgpCreateVertexBufferLayout(VertexLayoutSlot slot = VL_PTN);
	void wgpShutDown();
	void wgpCleanState();
	void wgpSamplersRelease();
	void wgpPipelinesRelease();
	void wgpShaderModulesRelease();
	void wgpPipelineLayoutsRelease();
	
	void wgpDraw();
	void wgpSubmitQueue();
	void wgpResize(uint32_t width, uint32_t height);
	void wgpToggleVerticalSync();
	void wgpConfigureSurface();
	void wgpProcessQueue();
	void wgpSetSurfaceColorFormat(WGPUTextureFormat textureFormat);
	void wgpSetSurfaceDepthFormat(WGPUTextureFormat textureFormat);
	void wgpSetMSAASampleCount(const uint32_t count);

	void wgpTextureAddUsage(WGPUTexture& texture, WGPUTextureView& depthTextureView, WGPUTextureUsage textureUsage);
	void wgpTextureRemoveUsage(WGPUTexture& texture, WGPUTextureView& depthTextureView, WGPUTextureUsage textureUsage);
	void wgpTextureSetUsage(WGPUTexture& texture, WGPUTextureView& depthTextureView, WGPUTextureUsage textureUsage);

	WGPURenderPassDepthStencilAttachment wgpCopyDepthStencilAttachment(const WGPURenderPassDepthStencilAttachment* src);
}

std::vector<WGPUVertexAttribute>& wgpVertexAttribute(VertexLayoutSlot vertexLayoutSlot);
std::vector<WGPUVertexBufferLayout>& wgpVertexBufferLayout(VertexLayoutSlot vertexLayoutSlot);

enum SamplerSlot {
	SS_LINEAR_CLAMP,
	SS_LINEAR_REPEAT,
	SS_NEAREST_CLAMP,
	SS_NEAREST_REPEAT,
	SS_0,
	SS_1,
	SS_2
};

enum RenderPipelineFlags {
	DEPTH_STENCIL_STATE = 1,
	BLEND_STATE = 2,
	FRAGMENT_STATE = 4
};

enum BlendMode {
	ALPHA_BLENDING,
	ALPHA_BLENDING_ONE,
	ADDITIVE_BLENDING_SRC,
	ADDITIVE_BLENDING_ONE
};

enum StencilMode {
	DEFAULT,
	SET,
	MASK
};

enum DepthMode {
	WRITE,
	PASS
};

enum ColorMode {
	WRITE_RGBA,
	WRITE_NONE
};

struct DepthConfig {
	int32_t depthBias;
	float depthBiasSlopeScale;
	float depthBiasClamp;
};

struct WgpContext {

	struct PipelineConfiguration {
		unsigned int flags;
		ColorMode colorMode;
		DepthMode depthMode;
		StencilMode stencilMode;
		BlendMode blendMode;
		WGPUTextureFormat colorTextureFormat;
		WGPUCullMode cullMode;
		std::vector<WGPUConstantEntry> constantEntries;
		DepthConfig depthConfig;
	};

	friend bool wgpCreateDevice(void* window);
	friend void wgpCleanState();
	friend void wgpSamplersRelease();
	friend void wgpPipelinesRelease();	
	friend void wgpShaderModulesRelease();
	friend void wgpPipelineLayoutsRelease();

	void createComputePipeline(const std::string& shaderModuleName,
		                       const std::string& entrypoint,
		                       const std::string& pipelineLayoutName,
		                       const std::function<std::vector<WGPUBindGroupLayout>()>& onBindGroupLayouts = NULL);

	void createComputePipeline(const std::string& shaderModuleName,
                               const std::string& entrypoint,
                               const std::string& pipelineLayoutName,
                               const std::vector<WGPUBindGroupLayout>& bindGroupLayouts);

	void createRenderPipeline(const std::string& shaderModuleName,
                              const std::string& pipelineLayoutName,
                              const VertexLayoutSlot vertexLayoutSlot, 
                              const std::function<std::vector<WGPUBindGroupLayout>()>& onBindGroupLayouts = NULL, 
                              uint32_t msaaSampleCount = 1u, 
                              WGPUPrimitiveTopology primitiveTopology = WGPUPrimitiveTopology::WGPUPrimitiveTopology_Undefined,
                              WGPUTextureFormat colorTextureFormat = WGPUTextureFormat::WGPUTextureFormat_Undefined,
                              WGPUTextureFormat depthTextureFormat = WGPUTextureFormat::WGPUTextureFormat_Undefined,
                              WGPUCompareFunction depthCompareFunction = WGPUCompareFunction::WGPUCompareFunction_Undefined,
                              const PipelineConfiguration configuration = { DEPTH_STENCIL_STATE | BLEND_STATE | FRAGMENT_STATE, ColorMode::WRITE_RGBA, DepthMode::WRITE, StencilMode::DEFAULT, BlendMode::ALPHA_BLENDING, WGPUTextureFormat_Undefined, WGPUCullMode_Undefined, {}, {0, 0.0f, 0.0f} });

	void createRenderPipeline(const std::string& shaderModuleName,
                              const std::string& pipelineLayoutName,
                              const VertexLayoutSlot vertexLayoutSlot,
                              const std::vector<WGPUBindGroupLayout>& bindGroupLayouts,
                              uint32_t msaaSampleCount = 1u,
                              WGPUPrimitiveTopology primitiveTopology = WGPUPrimitiveTopology::WGPUPrimitiveTopology_Undefined,
                              WGPUTextureFormat colorTextureFormat = WGPUTextureFormat::WGPUTextureFormat_Undefined,
                              WGPUTextureFormat depthTextureFormat = WGPUTextureFormat::WGPUTextureFormat_Undefined,
                              WGPUCompareFunction depthCompareFunction = WGPUCompareFunction::WGPUCompareFunction_Undefined,
                              const PipelineConfiguration configuration = { DEPTH_STENCIL_STATE | BLEND_STATE | FRAGMENT_STATE, ColorMode::WRITE_RGBA, DepthMode::WRITE, StencilMode::DEFAULT, BlendMode::ALPHA_BLENDING, WGPUTextureFormat_Undefined, WGPUCullMode_Undefined, {}, {0, 0.0f, 0.0f} });

	WgpBindGroupLayoutBuilder createBindGroupLayout();
	WgpBindGroupBuilder createRenderBindGroup(const std::string& pipelineName, uint32_t groupIndex = 0u);
	WgpBindGroupBuilder createComputeBindGroup(const std::string& pipelineName, uint32_t groupIndex = 0u);

	void addSampler(const WGPUSampler& sampler, SamplerSlot samplerSlot);
	const WGPUSampler& getSampler(SamplerSlot samplerSlot) const;
	void addSahderModule(const std::string& shaderModuleName, const std::string& stringPath, bool fromString = false);
	const WGPUShaderModule& getShaderModule(const std::string& shaderModuleName) const;
	const WGPUPipelineLayout& getPipelineLayout(const std::string& pipelineLayoutName) const;
	void setClearColor(const WGPUColor& clearColor);
	
	WGPUInstance instance = NULL;
	WGPUAdapter adapter = NULL;
	WGPUDevice device = NULL;
	WGPUSurface surface = NULL;
	WGPUQueue queue = NULL;
	WGPUCommandEncoder commandEncoder = NULL;
	WGPUColor clearColor = { 0.2f, 0.2f, 0.2f, 1.0f };
	
	WGPUTextureView depthTextureView = NULL;
	WGPUTexture depthTexture = NULL;
	WGPUTextureView msaaTextureView = NULL;
	WGPUTexture msaaTexture = NULL;
	uint32_t msaaSampleCount = 1u;

	WGPULimits limits = {};
	WGPUSurfaceConfiguration config = {};
	WGPUSurfaceCapabilities surfaceCapabilities;
	WGPUTextureFormat depthFormat = WGPUTextureFormat::WGPUTextureFormat_Depth24PlusStencil8;
	WGPUTextureFormat colorFormat = WGPUTextureFormat::WGPUTextureFormat_RGBA8Unorm;

	WgpDebugRenderer debugRenderer;

	std::unordered_map<std::string, WGPUComputePipeline> computePipelines;
	std::unordered_map<std::string, WGPURenderPipeline> renderPipelines;
	std::function<void(const WGPUCommandEncoder& commandEncoder, const WGPURenderPassDescriptor& renderPassDescriptor)> OnDraw = NULL;
	std::function<void()> OnPostDraw = NULL;
	std::function<void()> OnSurfaceChange = NULL;

private:

	std::unordered_map<std::string, WGPUPipelineLayout> pipelineLayouts;
	std::unordered_map<std::string, WGPUShaderModule> shaderModules;
	std::unordered_map<SamplerSlot, WGPUSampler> samplers;

	bool static IsBlendAble(WGPUTextureFormat textureFormat);
};