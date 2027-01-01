//////////////////////////////////////////////////////////////////////////////////////
// fvk_texture.h - The table of all textures that shaders can read.
//
// A draw gives the shader the number of a texture in this table, and the number of a sampler, which says
// how to read it. So nothing has to be made or changed for a draw with another texture.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FVK_TEXTURE_H_
#define _FVK_TEXTURE_H_ 1

#include "fvk_memory.h"


// The number of a sampler is the sum of these. Without WRAP, the last row or column of pixels is repeated.
// Without LINEAR, the nearest pixel or mipmap level is used. The graphics option for anisotropic filtering
// goes with MIN_LINEAR, which is for textures that are smaller in the picture than they are.
enum FVkSampler_e : u32 {
	FVK_SAMPLER_WRAP_S = 1,
	FVK_SAMPLER_WRAP_T = 2,
	FVK_SAMPLER_MAG_LINEAR = 4,
	FVK_SAMPLER_MIN_LINEAR = 8,
	FVK_SAMPLER_MIP_LINEAR = 16,

	FVK_SAMPLER_COUNT = 32
};


extern bool fvk_texture_Create( void );
extern void fvk_texture_Destroy( void );

// The card is done with the last frame that had this number.
extern void fvk_texture_BeginFrame( u32 nFrame );


// Returns the image's number in the table, or 0 if that is full, which is logged. Number 0 is never used, so
// shaders take it as "no texture". The image must be filled before something reads it.
extern u32 fvk_texture_Add( const FVkImage_t &Image );

// Allowed at any time, like fvk_memory_DestroyImage. 0 is fine too.
extern void fvk_texture_Remove( u32 nTexture );


// The table as set 0 of a pipeline layout, and for the commands that follow
extern VkDescriptorSetLayout fvk_texture_GetSetLayout( void );
extern void fvk_texture_Bind( VkCommandBuffer hCommands, VkPipelineLayout hLayout );

#endif
