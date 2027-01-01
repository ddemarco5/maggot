//////////////////////////////////////////////////////////////////////////////////////
// fvk_pipeline.h - Pipelines: the shaders, and the states that Vulkan wants to know together with them.
//
// The other states are given to the card right before drawing. These are the viewport, culling,
// the order of corners (topology), and the depth and stencil tests.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FVK_PIPELINE_H_
#define _FVK_PIPELINE_H_ 1

#include <compare>

#include "fvk_device.h"


// A vertex and a pixel shader that belong together
enum FVkShaders_e : u8 {
	FVK_SHADERS_DRAW,			// fdraw.vert and fdraw.frag

	FVK_SHADERS_COUNT
};

// How many numbers pick a variant of a shader. Only for things with a few possible values
constexpr u32 FVK_VARIANT_CONSTANTS = 2;

struct FVkPipelineKey_t {
	FVkShaders_e nShaders;
	VkPrimitiveTopology nTopology;		// Only points, lines or triangles. Strips of them can use the same pipeline
	VkPolygonMode nFill;
	VkBlendFactor nBlendSrc, nBlendDst;	// For alpha too
	VkColorComponentFlags nColorMask;
	u32 anVariant[FVK_VARIANT_CONSTANTS];	// The constants 0 and so on of the pixel shader

	auto operator<=>( const FVkPipelineKey_t & ) const = default;
};

// What the vertex shader FVK_SHADERS_DRAW reads
struct FVkDrawVtx_t {
	f32 fX, fY, fZ;
	u32 nColor;					// Alpha, red, green and blue, from the highest byte to the lowest
	f32 fS, fT;					// Where in the texture
};

// How many bytes of constants a draw can have. Every card has room for these.
constexpr u32 FVK_MAX_CONSTANT_BYTES = 128;


extern bool fvk_pipeline_Create( void );
extern void fvk_pipeline_Destroy( void );

// All pipelines have this one: the table of textures (fvk_texture.h), and constants that both shaders can read.
extern VkPipelineLayout fvk_pipeline_GetLayout( void );

// Made when it is first asked for. NULL if that didn't work, which is logged once.
extern VkPipeline fvk_pipeline_Get( const FVkPipelineKey_t &Key );

#endif
