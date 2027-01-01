//////////////////////////////////////////////////////////////////////////////////////
// fvk_pipeline.cpp - Pipelines: the shaders, and the states that Vulkan wants to know together with them.
//
// TODO: Keep them on disk, and make them while a level is loading (step 5p in docs/PORT_PLAN.md).
//////////////////////////////////////////////////////////////////////////////////////

#include "fvk_pipeline.h"

#include <chrono>
#include <cstddef>
#include <iterator>
#include <map>

#include "fmath.h"
#include "fvk_frame.h"
#include "fvk_texture.h"


namespace {

// The build makes these from the files in shaders/. See CMakeLists.txt.
constexpr u32 _DRAW_VERT[] =
#include "fdraw.vert.inc"
;
constexpr u32 _DRAW_FRAG[] =
#include "fdraw.frag.inc"
;

struct ShaderCode_t {
	const u32 *pVert;
	size_t nVertBytes;
	const u32 *pFrag;
	size_t nFragBytes;
};
constexpr ShaderCode_t _SHADER_CODE[FVK_SHADERS_COUNT] = {
	{ _DRAW_VERT, sizeof( _DRAW_VERT ), _DRAW_FRAG, sizeof( _DRAW_FRAG ) },
};

constexpr VkVertexInputBindingDescription _DRAW_BINDING = { 0, sizeof( FVkDrawVtx_t ), VK_VERTEX_INPUT_RATE_VERTEX };
constexpr VkVertexInputAttributeDescription _DRAW_ATTRIBUTES[] = {
	{ 0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof( FVkDrawVtx_t, fX ) },
	{ 1, 0, VK_FORMAT_B8G8R8A8_UNORM, offsetof( FVkDrawVtx_t, nColor ) },
	{ 2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof( FVkDrawVtx_t, fS ) },
};

constexpr VkDynamicState _DYNAMIC_STATES[] = {
	VK_DYNAMIC_STATE_VIEWPORT,
	VK_DYNAMIC_STATE_SCISSOR,
	VK_DYNAMIC_STATE_PRIMITIVE_TOPOLOGY,
	VK_DYNAMIC_STATE_CULL_MODE,
	VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE,
	VK_DYNAMIC_STATE_DEPTH_COMPARE_OP,
	VK_DYNAMIC_STATE_STENCIL_TEST_ENABLE,
	VK_DYNAMIC_STATE_STENCIL_OP,
	VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK,
	VK_DYNAMIC_STATE_STENCIL_WRITE_MASK,
	VK_DYNAMIC_STATE_STENCIL_REFERENCE,
};

VkPipelineLayout _hLayout;
VkPipelineCache _hCache;			// Parts that pipelines have in common
std::map<FVkPipelineKey_t, VkPipeline> _Pipelines;
f32 _fSlowestMs;					// The longest that making one of them took. The game waits for it


// Only needed while a pipeline is made
struct Shader_t {
	VkShaderModule hModule = VK_NULL_HANDLE;

	Shader_t( const u32 *pCode, size_t nBytes ) {
		VkShaderModuleCreateInfo Info = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
		Info.codeSize = nBytes;
		Info.pCode = pCode;
		if( !fvk_Check( vkCreateShaderModule( FVk_Device.hDevice, &Info, nullptr, &hModule ), "vkCreateShaderModule" ) ) {
			hModule = VK_NULL_HANDLE;
		}
	}
	~Shader_t() { vkDestroyShaderModule( FVk_Device.hDevice, hModule, nullptr ); }
	Shader_t( const Shader_t & ) = delete;
	Shader_t &operator=( const Shader_t & ) = delete;
};


VkPipeline _Make( const FVkPipelineKey_t &Key ) {
	const ShaderCode_t &Code = _SHADER_CODE[Key.nShaders];
	const Shader_t Vert( Code.pVert, Code.nVertBytes );
	const Shader_t Frag( Code.pFrag, Code.nFragBytes );
	if( !Vert.hModule || !Frag.hModule ) {
		return VK_NULL_HANDLE;
	}

	VkSpecializationMapEntry aEntries[FVK_VARIANT_CONSTANTS];
	for( u32 i = 0; i < FVK_VARIANT_CONSTANTS; ++i ) {
		aEntries[i] = { i, i * (u32)sizeof( u32 ), sizeof( u32 ) };
	}
	const VkSpecializationInfo Variant = { FVK_VARIANT_CONSTANTS, aEntries, sizeof( Key.anVariant ), Key.anVariant };
	VkPipelineShaderStageCreateInfo aStages[2] = { { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO },
												   { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO } };
	aStages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
	aStages[0].module = Vert.hModule;
	aStages[0].pName = "main";
	aStages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
	aStages[1].module = Frag.hModule;
	aStages[1].pName = "main";
	aStages[1].pSpecializationInfo = &Variant;

	VkPipelineVertexInputStateCreateInfo Vertices = { VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
	Vertices.vertexBindingDescriptionCount = 1;
	Vertices.pVertexBindingDescriptions = &_DRAW_BINDING;
	Vertices.vertexAttributeDescriptionCount = (u32)std::size( _DRAW_ATTRIBUTES );
	Vertices.pVertexAttributeDescriptions = _DRAW_ATTRIBUTES;

	VkPipelineInputAssemblyStateCreateInfo Assembly = { VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
	Assembly.topology = Key.nTopology;

	VkPipelineViewportStateCreateInfo Viewport = { VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
	Viewport.viewportCount = 1;
	Viewport.scissorCount = 1;

	// Direct3D draws lines pixel by pixel. Vulkan's normal ones are thin rectangles, which cover other pixels.
	VkPipelineRasterizationLineStateCreateInfoEXT Lines = { VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_LINE_STATE_CREATE_INFO_EXT };
	Lines.lineRasterizationMode = VK_LINE_RASTERIZATION_MODE_BRESENHAM_EXT;
	VkPipelineRasterizationStateCreateInfo Raster = { VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
	Raster.pNext = FVk_Device.bPixelLines ? &Lines : nullptr;
	Raster.polygonMode = FVk_Device.bFillModes ? Key.nFill : VK_POLYGON_MODE_FILL;
	Raster.frontFace = VK_FRONT_FACE_CLOCKWISE;
	Raster.lineWidth = 1.0f;

	VkPipelineMultisampleStateCreateInfo Samples = { VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
	Samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

	// Without the test, depth wouldn't be written either. There is a test that always passes.
	VkPipelineDepthStencilStateCreateInfo Depth = { VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
	Depth.depthTestEnable = VK_TRUE;

	VkPipelineColorBlendAttachmentState Blend = {};
	Blend.blendEnable = Key.nBlendSrc != VK_BLEND_FACTOR_ONE || Key.nBlendDst != VK_BLEND_FACTOR_ZERO;
	Blend.srcColorBlendFactor = Blend.srcAlphaBlendFactor = Key.nBlendSrc;
	Blend.dstColorBlendFactor = Blend.dstAlphaBlendFactor = Key.nBlendDst;
	Blend.colorWriteMask = Key.nColorMask;
	VkPipelineColorBlendStateCreateInfo Blends = { VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
	Blends.attachmentCount = 1;
	Blends.pAttachments = &Blend;

	VkPipelineDynamicStateCreateInfo Dynamic = { VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO };
	Dynamic.dynamicStateCount = (u32)std::size( _DYNAMIC_STATES );
	Dynamic.pDynamicStates = _DYNAMIC_STATES;

	const VkFormat nColorFormat = FVK_COLOR_FORMAT;
	VkPipelineRenderingCreateInfo Targets = { VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO };
	Targets.colorAttachmentCount = 1;
	Targets.pColorAttachmentFormats = &nColorFormat;
	Targets.depthAttachmentFormat = Targets.stencilAttachmentFormat = fvk_frame_GetDepthFormat();

	VkGraphicsPipelineCreateInfo Info = { VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &Targets };
	Info.stageCount = (u32)std::size( aStages );
	Info.pStages = aStages;
	Info.pVertexInputState = &Vertices;
	Info.pInputAssemblyState = &Assembly;
	Info.pViewportState = &Viewport;
	Info.pRasterizationState = &Raster;
	Info.pMultisampleState = &Samples;
	Info.pDepthStencilState = &Depth;
	Info.pColorBlendState = &Blends;
	Info.pDynamicState = &Dynamic;
	Info.layout = _hLayout;
	VkPipeline hPipeline;
	if( !fvk_Check( vkCreateGraphicsPipelines( FVk_Device.hDevice, _hCache, 1, &Info, nullptr, &hPipeline ), "vkCreateGraphicsPipelines" ) ) {
		return VK_NULL_HANDLE;
	}
	return hPipeline;
}

}	// namespace


bool fvk_pipeline_Create( void ) {
	const VkPushConstantRange Constants = { VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, FVK_MAX_CONSTANT_BYTES };
	const VkDescriptorSetLayout hTextures = fvk_texture_GetSetLayout();
	VkPipelineLayoutCreateInfo Layout = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
	Layout.setLayoutCount = 1;
	Layout.pSetLayouts = &hTextures;
	Layout.pushConstantRangeCount = 1;
	Layout.pPushConstantRanges = &Constants;
	const VkPipelineCacheCreateInfo Cache = { VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO };
	return fvk_Check( vkCreatePipelineLayout( FVk_Device.hDevice, &Layout, nullptr, &_hLayout ), "vkCreatePipelineLayout" ) &&
		   fvk_Check( vkCreatePipelineCache( FVk_Device.hDevice, &Cache, nullptr, &_hCache ), "vkCreatePipelineCache" );
}


void fvk_pipeline_Destroy( void ) {
	DEVPRINTF( "fvk: made %u pipelines. The slowest took %.1f ms.\n", (u32)_Pipelines.size(), _fSlowestMs );
	_fSlowestMs = 0.0f;
	for( const auto &[Key, hPipeline] : _Pipelines ) {
		vkDestroyPipeline( FVk_Device.hDevice, hPipeline, nullptr );
	}
	_Pipelines.clear();
	vkDestroyPipelineCache( FVk_Device.hDevice, _hCache, nullptr );
	vkDestroyPipelineLayout( FVk_Device.hDevice, _hLayout, nullptr );
	_hCache = VK_NULL_HANDLE;
	_hLayout = VK_NULL_HANDLE;
}


VkPipelineLayout fvk_pipeline_GetLayout( void ) {
	return _hLayout;
}


VkPipeline fvk_pipeline_Get( const FVkPipelineKey_t &Key ) {
	// One that couldn't be made is kept too, so that it isn't tried again.
	const auto [it, bNew] = _Pipelines.try_emplace( Key, VkPipeline( VK_NULL_HANDLE ) );
	if( bNew ) {
		const auto Start = std::chrono::steady_clock::now();
		it->second = _Make( Key );
		const std::chrono::duration<f32, std::milli> Ms = std::chrono::steady_clock::now() - Start;
		_fSlowestMs = FMATH_MAX( _fSlowestMs, Ms.count() );
	}
	return it->second;
}
