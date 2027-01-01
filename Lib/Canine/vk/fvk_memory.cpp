//////////////////////////////////////////////////////////////////////////////////////
// fvk_memory.cpp - Buffers and images on the graphics card, and data that lasts for one frame.
//////////////////////////////////////////////////////////////////////////////////////

#include "fvk_memory.h"

#include "fmath.h"
#include "fvk_frame.h"


namespace {

// Enough for most frames. A frame that needs more gets another block, and keeps it.
constexpr u32 _FRAME_BLOCK_BYTES = 4 * 1024 * 1024;

constexpr VkBufferUsageFlags _FRAME_USAGE = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
											VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;

struct Frame_t {
	CFVkStack Data{ _FRAME_BLOCK_BYTES, _FRAME_USAGE };

	// Were destroyed during this frame, so the card may still use them.
	std::vector<FVkBuffer_t> OldBuffers;
	std::vector<FVkImage_t> OldImages;
};

Frame_t _aFrames[FVK_FRAMES_IN_FLIGHT];
u32 _nFrame;


void _FreeOld( Frame_t *pFrame ) {
	for( const FVkBuffer_t &Buffer : pFrame->OldBuffers ) {
		vmaDestroyBuffer( FVk_Device.hAllocator, Buffer.hBuffer, Buffer.hMemory );
	}
	pFrame->OldBuffers.clear();
	for( const FVkImage_t &Image : pFrame->OldImages ) {
		vkDestroyImageView( FVk_Device.hDevice, Image.hView, nullptr );
		vmaDestroyImage( FVk_Device.hAllocator, Image.hImage, Image.hMemory );
	}
	pFrame->OldImages.clear();
}

}	// namespace


void fvk_memory_Destroy( void ) {
	for( Frame_t &Frame : _aFrames ) {
		_FreeOld( &Frame );
		Frame.Data.Reset( 0 );
	}
	_nFrame = 0;
}


void fvk_memory_BeginFrame( u32 nFrame ) {
	_nFrame = nFrame;
	_FreeOld( &_aFrames[nFrame] );
	_aFrames[nFrame].Data.Reset( UINT32_MAX );
}


bool fvk_memory_CreateBuffer( u32 nBytes, VkBufferUsageFlags nUsage, FVkBuffer_t *pBuffer ) {
	*pBuffer = {};
	VkBufferCreateInfo Info = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
	Info.size = nBytes;
	Info.usage = nUsage | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
	Info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	VmaAllocationCreateInfo Memory = {};
	Memory.usage = VMA_MEMORY_USAGE_AUTO;
	return fvk_Check( vmaCreateBuffer( FVk_Device.hAllocator, &Info, &Memory, &pBuffer->hBuffer, &pBuffer->hMemory, nullptr ), "vmaCreateBuffer" );
}


void fvk_memory_DestroyBuffer( FVkBuffer_t *pBuffer ) {
	if( pBuffer->hBuffer ) {
		fvk_frame_Prepare();
		_aFrames[_nFrame].OldBuffers.push_back( *pBuffer );
	}
	*pBuffer = {};
}


bool fvk_memory_CreateImage( const FVkImageDesc_t &Desc, FVkImage_t *pImage ) {
	constexpr VkImageUsageFlags _DRAWN_TO = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
	const bool bDepth = ( Desc.nUsage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT ) != 0;

	*pImage = {};
	VkImageCreateInfo Info = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
	Info.imageType = VK_IMAGE_TYPE_2D;
	Info.format = Desc.nFormat;
	Info.extent = { Desc.Size.width, Desc.Size.height, 1 };
	Info.mipLevels = Desc.nLevels;
	Info.arrayLayers = 1;
	Info.samples = VK_SAMPLE_COUNT_1_BIT;
	Info.tiling = VK_IMAGE_TILING_OPTIMAL;
	Info.usage = Desc.nUsage;
	Info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	Info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

	// Drivers like the images that are drawn to in memory of their own.
	VmaAllocationCreateInfo Memory = {};
	Memory.usage = VMA_MEMORY_USAGE_AUTO;
	Memory.flags = ( Desc.nUsage & _DRAWN_TO ) ? VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT : 0;
	if( !fvk_Check( vmaCreateImage( FVk_Device.hAllocator, &Info, &Memory, &pImage->hImage, &pImage->hMemory, nullptr ), "vmaCreateImage" ) ) {
		return false;
	}
	pImage->Desc = Desc;

	VkImageViewCreateInfo View = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
	View.image = pImage->hImage;
	View.viewType = VK_IMAGE_VIEW_TYPE_2D;
	View.format = Desc.nFormat;
	View.components = Desc.Swizzle;
	View.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, Desc.nLevels, 0, 1 };
	if( bDepth ) {
		View.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
	}
	if( !fvk_Check( vkCreateImageView( FVk_Device.hDevice, &View, nullptr, &pImage->hView ), "vkCreateImageView" ) ) {
		vmaDestroyImage( FVk_Device.hAllocator, pImage->hImage, pImage->hMemory );
		*pImage = {};
		return false;
	}
	return true;
}


void fvk_memory_DestroyImage( FVkImage_t *pImage ) {
	if( pImage->hImage ) {
		fvk_frame_Prepare();
		_aFrames[_nFrame].OldImages.push_back( *pImage );
	}
	*pImage = {};
}


bool fvk_memory_AllocFrameData( u32 nBytes, u32 nAlign, FVkFrameData_t *pData ) {
	return fvk_frame_Prepare() && _aFrames[_nFrame].Data.Alloc( nBytes, nAlign, pData );
}


bool CFVkStack::Alloc( u32 nBytes, u32 nAlign, FVkFrameData_t *pData ) {
	FASSERT( nBytes && nAlign );

	// Blocks that are kept can be too small for this one. Then the next is tried.
	for( ; m_nBlock < m_Blocks.size(); ++m_nBlock, m_nAt = 0 ) {
		const u64 nStart = ( (u64)m_nAt + nAlign - 1 ) / nAlign * nAlign;
		if( nStart + nBytes <= m_Blocks[m_nBlock].nBytes ) {
			m_nUsedBytes += (u32)nStart - m_nAt + nBytes;
			m_nAt = (u32)nStart + nBytes;
			*pData = { m_Blocks[m_nBlock].pData + nStart, m_Blocks[m_nBlock].Buffer.hBuffer, nStart };
			return true;
		}
	}

	if( !_AddBlock( FMATH_MAX( nBytes, m_nBlockBytes ) ) ) {
		*pData = {};
		return false;
	}
	m_nAt = nBytes;
	m_nUsedBytes += nBytes;
	*pData = { m_Blocks[m_nBlock].pData, m_Blocks[m_nBlock].Buffer.hBuffer, 0 };
	return true;
}


void CFVkStack::Reset( u32 nKeepBlocks ) {
	while( m_Blocks.size() > nKeepBlocks ) {
		const FVkBuffer_t &Buffer = m_Blocks.back().Buffer;
		vmaDestroyBuffer( FVk_Device.hAllocator, Buffer.hBuffer, Buffer.hMemory );
		m_Blocks.pop_back();
	}
	m_nBlock = 0;
	m_nAt = 0;
	m_nUsedBytes = 0;
}


bool CFVkStack::_AddBlock( u32 nBytes ) {
	VkBufferCreateInfo Info = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
	Info.size = nBytes;
	Info.usage = m_nUsage;
	Info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	// Coherent: the card sees what was written without being told. There always is such memory.
	VmaAllocationCreateInfo Memory = {};
	Memory.usage = VMA_MEMORY_USAGE_AUTO;
	Memory.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
	Memory.requiredFlags = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

	Block_t Block = {};
	VmaAllocationInfo Made;
	if( !fvk_Check( vmaCreateBuffer( FVk_Device.hAllocator, &Info, &Memory, &Block.Buffer.hBuffer, &Block.Buffer.hMemory, &Made ), "vmaCreateBuffer" ) ) {
		return false;
	}
	Block.pData = (u8 *)Made.pMappedData;
	Block.nBytes = nBytes;
	m_Blocks.push_back( Block );
	m_nBlock = m_Blocks.size() - 1;
	return true;
}
