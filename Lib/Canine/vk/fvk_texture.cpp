//////////////////////////////////////////////////////////////////////////////////////
// fvk_texture.cpp - The table of all textures that shaders can read.
//////////////////////////////////////////////////////////////////////////////////////

#include "fvk_texture.h"

#include <iterator>

#include "fmath.h"
#include "fvk_frame.h"


namespace {

// The size of the table, which the shaders have too. A level has a few hundred textures.
constexpr u32 _MAX_TEXTURES = 4096;

constexpr u32 _IMAGES = 0;			// Bindings in the shaders
constexpr u32 _SAMPLERS = 1;

VkDescriptorSetLayout _hSetLayout;
VkDescriptorPool _hPool;
VkDescriptorSet _hSet;
VkSampler _ahSamplers[FVK_SAMPLER_COUNT];

u32 _nEnd = 1;						// From here on, no number was ever used
std::vector<u32> _Free;
std::vector<u32> _aOld[FVK_FRAMES_IN_FLIGHT];		// Removed during this frame, so the card may still use them
u32 _nFrame;


bool _MakeSamplers( void ) {
	VkPhysicalDeviceProperties Properties;
	vkGetPhysicalDeviceProperties( FVk_Device.hCard, &Properties );
	const f32 fMax = FVk_Device.bAnisotropy ? Properties.limits.maxSamplerAnisotropy : 1.0f;
	const f32 fAnisotropy = FMATH_MIN( (f32)Fang_ConfigDefs.nTex_MaxAnisotropy, fMax );

	for( u32 i = 0; i < FVK_SAMPLER_COUNT; ++i ) {
		const auto GetWrap = [=]( u32 nFlag ) { return ( i & nFlag ) ? VK_SAMPLER_ADDRESS_MODE_REPEAT : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; };
		const auto GetFilter = [=]( u32 nFlag ) { return ( i & nFlag ) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST; };
		VkSamplerCreateInfo Info = { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
		Info.magFilter = GetFilter( FVK_SAMPLER_MAG_LINEAR );
		Info.minFilter = GetFilter( FVK_SAMPLER_MIN_LINEAR );
		Info.mipmapMode = ( i & FVK_SAMPLER_MIP_LINEAR ) ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
		Info.addressModeU = GetWrap( FVK_SAMPLER_WRAP_S );
		Info.addressModeV = GetWrap( FVK_SAMPLER_WRAP_T );
		Info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		Info.anisotropyEnable = fAnisotropy > 1.0f && ( i & FVK_SAMPLER_MIN_LINEAR );
		Info.maxAnisotropy = FMATH_MAX( 1.0f, fAnisotropy );
		Info.maxLod = VK_LOD_CLAMP_NONE;
		if( !fvk_Check( vkCreateSampler( FVk_Device.hDevice, &Info, nullptr, &_ahSamplers[i] ), "vkCreateSampler" ) ) {
			_ahSamplers[i] = VK_NULL_HANDLE;
			return false;
		}
	}
	DEVPRINTF( "fvk: anisotropic filtering %ux.\n", (u32)FMATH_MAX( 1.0f, fAnisotropy ) );
	return true;
}


bool _MakeSet( void ) {
	VkDescriptorSetLayoutBinding aBindings[2] = {};
	aBindings[0].binding = _IMAGES;
	aBindings[0].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
	aBindings[0].descriptorCount = _MAX_TEXTURES;
	aBindings[0].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
	aBindings[1].binding = _SAMPLERS;
	aBindings[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
	aBindings[1].descriptorCount = FVK_SAMPLER_COUNT;
	aBindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
	aBindings[1].pImmutableSamplers = _ahSamplers;

	// Images are added while the card draws with the others. Numbers that no draw uses can be empty.
	constexpr VkDescriptorBindingFlags _CHANGES = VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
												  VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT |
												  VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT;
	const VkDescriptorBindingFlags anFlags[2] = { _CHANGES, 0 };
	VkDescriptorSetLayoutBindingFlagsCreateInfo Flags = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO };
	Flags.bindingCount = (u32)std::size( anFlags );
	Flags.pBindingFlags = anFlags;

	VkDescriptorSetLayoutCreateInfo Layout = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, &Flags };
	Layout.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
	Layout.bindingCount = (u32)std::size( aBindings );
	Layout.pBindings = aBindings;
	if( !fvk_Check( vkCreateDescriptorSetLayout( FVk_Device.hDevice, &Layout, nullptr, &_hSetLayout ), "vkCreateDescriptorSetLayout" ) ) {
		return false;
	}

	const VkDescriptorPoolSize aSizes[2] = { { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, _MAX_TEXTURES }, { VK_DESCRIPTOR_TYPE_SAMPLER, FVK_SAMPLER_COUNT } };
	VkDescriptorPoolCreateInfo Pool = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
	Pool.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
	Pool.maxSets = 1;
	Pool.poolSizeCount = (u32)std::size( aSizes );
	Pool.pPoolSizes = aSizes;
	if( !fvk_Check( vkCreateDescriptorPool( FVk_Device.hDevice, &Pool, nullptr, &_hPool ), "vkCreateDescriptorPool" ) ) {
		return false;
	}

	VkDescriptorSetAllocateInfo Set = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
	Set.descriptorPool = _hPool;
	Set.descriptorSetCount = 1;
	Set.pSetLayouts = &_hSetLayout;
	return fvk_Check( vkAllocateDescriptorSets( FVk_Device.hDevice, &Set, &_hSet ), "vkAllocateDescriptorSets" );
}

}	// namespace


bool fvk_texture_Create( void ) {
	return _MakeSamplers() && _MakeSet();
}


void fvk_texture_Destroy( void ) {
	DEVPRINTF( "fvk: there were at most %u textures at once.\n", _nEnd - 1 );
	vkDestroyDescriptorPool( FVk_Device.hDevice, _hPool, nullptr );			// And its set
	vkDestroyDescriptorSetLayout( FVk_Device.hDevice, _hSetLayout, nullptr );
	_hPool = VK_NULL_HANDLE;
	_hSet = VK_NULL_HANDLE;
	_hSetLayout = VK_NULL_HANDLE;
	for( VkSampler &hSampler : _ahSamplers ) {
		vkDestroySampler( FVk_Device.hDevice, hSampler, nullptr );
		hSampler = VK_NULL_HANDLE;
	}

	_nEnd = 1;
	_Free.clear();
	for( std::vector<u32> &Old : _aOld ) {
		Old.clear();
	}
	_nFrame = 0;
}


void fvk_texture_BeginFrame( u32 nFrame ) {
	_nFrame = nFrame;
	_Free.insert( _Free.end(), _aOld[nFrame].begin(), _aOld[nFrame].end() );
	_aOld[nFrame].clear();
}


u32 fvk_texture_Add( const FVkImage_t &Image ) {
	u32 nTexture;
	if( !_Free.empty() ) {
		nTexture = _Free.back();
		_Free.pop_back();
	} else if( _nEnd < _MAX_TEXTURES ) {
		nTexture = _nEnd++;
	} else {
		DEVPRINTF( "fvk: there are more than %u textures.\n", _MAX_TEXTURES - 1 );
		return 0;
	}

	const VkDescriptorImageInfo Info = { VK_NULL_HANDLE, Image.hView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
	VkWriteDescriptorSet Write = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
	Write.dstSet = _hSet;
	Write.dstBinding = _IMAGES;
	Write.dstArrayElement = nTexture;
	Write.descriptorCount = 1;
	Write.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
	Write.pImageInfo = &Info;
	vkUpdateDescriptorSets( FVk_Device.hDevice, 1, &Write, 0, nullptr );
	return nTexture;
}


void fvk_texture_Remove( u32 nTexture ) {
	if( nTexture ) {
		fvk_frame_Prepare();
		_aOld[_nFrame].push_back( nTexture );
	}
}


VkDescriptorSetLayout fvk_texture_GetSetLayout( void ) {
	return _hSetLayout;
}


void fvk_texture_Bind( VkCommandBuffer hCommands, VkPipelineLayout hLayout ) {
	vkCmdBindDescriptorSets( hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, hLayout, 0, 1, &_hSet, 0, nullptr );
}
