//////////////////////////////////////////////////////////////////////////////////////
// fvk_upload.cpp - Fills buffers and images on the graphics card.
//
// The processor can't write to most of the card's memory. So the data goes to memory that both can
// reach, and the card copies it from there.
//////////////////////////////////////////////////////////////////////////////////////

#include "fvk_upload.h"

#include <cstring>

#include "fmath.h"
#include "fvk_frame.h"


namespace {

// Loading a level uploads all of it in one frame. This much can wait for the card, and then the
// loading waits too. In 32-bit, there isn't room for a whole level twice.
constexpr u32 _MAX_WAITING_BYTES = 32 * 1024 * 1024;
constexpr u32 _BLOCK_BYTES = 8 * 1024 * 1024;

// Enough for the pixels of every format, and what cards prefer for copies
constexpr u32 _ALIGN = 256;

// Images of 16384 texels have this many.
constexpr u32 _MAX_LEVELS = 15;

struct Frame_t {
	VkCommandPool hPool;
	VkCommandBuffer hCommands;
	CFVkStack Waiting{ _BLOCK_BYTES, VK_BUFFER_USAGE_TRANSFER_SRC_BIT };
};

Frame_t _aFrames[FVK_FRAMES_IN_FLIGHT];
u32 _nFrame;
bool _bRecording;
VkFence _hSent;					// For uploads that don't wait for their frame


void _Barrier( VkCommandBuffer hCommands, VkPipelineStageFlags2 nBeforeStages, VkAccessFlags2 nBeforeAccess,
			   VkPipelineStageFlags2 nAfterStages, VkAccessFlags2 nAfterAccess ) {
	VkMemoryBarrier2 Barrier = { VK_STRUCTURE_TYPE_MEMORY_BARRIER_2 };
	Barrier.srcStageMask = nBeforeStages;
	Barrier.srcAccessMask = nBeforeAccess;
	Barrier.dstStageMask = nAfterStages;
	Barrier.dstAccessMask = nAfterAccess;
	VkDependencyInfo Info = { VK_STRUCTURE_TYPE_DEPENDENCY_INFO };
	Info.memoryBarrierCount = 1;
	Info.pMemoryBarriers = &Barrier;
	vkCmdPipelineBarrier2( hCommands, &Info );
}


void _ImageBarrier( VkCommandBuffer hCommands, const FVkImage_t &Image, VkImageLayout nOldLayout,
					VkPipelineStageFlags2 nAfterStages, VkAccessFlags2 nAfterAccess, VkImageLayout nNewLayout ) {
	VkImageMemoryBarrier2 Barrier = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2 };
	Barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
	Barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
	Barrier.dstStageMask = nAfterStages;
	Barrier.dstAccessMask = nAfterAccess;
	Barrier.oldLayout = nOldLayout;
	Barrier.newLayout = nNewLayout;
	Barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	Barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	Barrier.image = Image.hImage;
	Barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, Image.Desc.nLevels, 0, 1 };
	VkDependencyInfo Info = { VK_STRUCTURE_TYPE_DEPENDENCY_INFO };
	Info.imageMemoryBarrierCount = 1;
	Info.pImageMemoryBarriers = &Barrier;
	vkCmdPipelineBarrier2( hCommands, &Info );
}


VkCommandBuffer _GetCommands( void ) {
	const Frame_t &Frame = _aFrames[_nFrame];
	if( _bRecording ) {
		return Frame.hCommands;
	}
	VkCommandBufferBeginInfo Info = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
	Info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	if( !fvk_Check( vkResetCommandPool( FVk_Device.hDevice, Frame.hPool, 0 ), "vkResetCommandPool" ) ||
		!fvk_Check( vkBeginCommandBuffer( Frame.hCommands, &Info ), "vkBeginCommandBuffer" ) ) {
		return VK_NULL_HANDLE;
	}
	_bRecording = true;

	// The last frame may still read what is written here.
	_Barrier( Frame.hCommands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT,
			  VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT );
	return Frame.hCommands;
}


// Sends what there is without the rest of the frame, and waits until it is copied.
bool _SendNow( void ) {
	VkCommandBufferSubmitInfo Commands = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO };
	Commands.commandBuffer = fvk_upload_Finish();
	if( !Commands.commandBuffer ) {
		return false;
	}
	VkSubmitInfo2 Info = { VK_STRUCTURE_TYPE_SUBMIT_INFO_2 };
	Info.commandBufferInfoCount = 1;
	Info.pCommandBufferInfos = &Commands;
	if( !fvk_Check( vkResetFences( FVk_Device.hDevice, 1, &_hSent ), "vkResetFences" ) ||
		!fvk_Check( vkQueueSubmit2( FVk_Device.hQueue, 1, &Info, _hSent ), "vkQueueSubmit2" ) ||
		!fvk_Check( vkWaitForFences( FVk_Device.hDevice, 1, &_hSent, VK_TRUE, UINT64_MAX ), "vkWaitForFences" ) ) {
		return false;
	}
	_aFrames[_nFrame].Waiting.Reset( 1 );
	return true;
}


// Returns the commands that the copy goes into, and memory for nBytes of data.
VkCommandBuffer _Begin( u32 nBytes, FVkFrameData_t *pData ) {
	if( !fvk_frame_Prepare() ) {
		return VK_NULL_HANDLE;
	}
	CFVkStack &Waiting = _aFrames[_nFrame].Waiting;
	if( Waiting.GetUsedBytes() && (u64)Waiting.GetUsedBytes() + nBytes > _MAX_WAITING_BYTES && _bRecording && !_SendNow() ) {
		return VK_NULL_HANDLE;
	}
	return Waiting.Alloc( nBytes, _ALIGN, pData ) ? _GetCommands() : VK_NULL_HANDLE;
}


u32 _AlignUp( u32 nBytes ) {
	return ( nBytes + _ALIGN - 1 ) / _ALIGN * _ALIGN;
}

}	// namespace


bool fvk_upload_Create( void ) {
	for( Frame_t &Frame : _aFrames ) {
		VkCommandPoolCreateInfo Pool = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
		Pool.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
		Pool.queueFamilyIndex = FVk_Device.nQueueFamily;
		if( !fvk_Check( vkCreateCommandPool( FVk_Device.hDevice, &Pool, nullptr, &Frame.hPool ), "vkCreateCommandPool" ) ) {
			return false;
		}
		VkCommandBufferAllocateInfo Commands = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
		Commands.commandPool = Frame.hPool;
		Commands.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
		Commands.commandBufferCount = 1;
		if( !fvk_Check( vkAllocateCommandBuffers( FVk_Device.hDevice, &Commands, &Frame.hCommands ), "vkAllocateCommandBuffers" ) ) {
			return false;
		}
	}
	const VkFenceCreateInfo Fence = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
	return fvk_Check( vkCreateFence( FVk_Device.hDevice, &Fence, nullptr, &_hSent ), "vkCreateFence" );
}


void fvk_upload_Destroy( void ) {
	for( Frame_t &Frame : _aFrames ) {
		vkDestroyCommandPool( FVk_Device.hDevice, Frame.hPool, nullptr );		// And its commands
		Frame.hPool = VK_NULL_HANDLE;
		Frame.hCommands = VK_NULL_HANDLE;
		Frame.Waiting.Reset( 0 );
	}
	vkDestroyFence( FVk_Device.hDevice, _hSent, nullptr );
	_hSent = VK_NULL_HANDLE;
	_nFrame = 0;
	_bRecording = false;
}


void fvk_upload_BeginFrame( u32 nFrame ) {
	FASSERT( !_bRecording );
	_nFrame = nFrame;
	_aFrames[nFrame].Waiting.Reset( 1 );
}


VkCommandBuffer fvk_upload_Finish( void ) {
	if( !_bRecording ) {
		return VK_NULL_HANDLE;
	}
	const VkCommandBuffer hCommands = _aFrames[_nFrame].hCommands;
	_Barrier( hCommands, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
			  VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT );
	_bRecording = false;
	return fvk_Check( vkEndCommandBuffer( hCommands ), "vkEndCommandBuffer" ) ? hCommands : VK_NULL_HANDLE;
}


bool fvk_upload_Buffer( const FVkBuffer_t &Buffer, u32 nOffset, const void *pData, u32 nBytes ) {
	FVkFrameData_t From;
	const VkCommandBuffer hCommands = _Begin( nBytes, &From );
	if( !hCommands ) {
		return false;
	}
	std::memcpy( From.pData, pData, nBytes );

	// After an earlier upload to the same place
	_Barrier( hCommands, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
			  VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT );
	const VkBufferCopy Region = { From.nOffset, nOffset, nBytes };
	vkCmdCopyBuffer( hCommands, From.hBuffer, Buffer.hBuffer, 1, &Region );
	return true;
}


bool fvk_upload_Image( const FVkImage_t &Image, const FVkLevel_t *paLevels ) {
	const u32 nLevels = Image.Desc.nLevels;
	FASSERT( nLevels <= _MAX_LEVELS );
	u32 nBytes = 0;
	for( u32 i = 0; i < nLevels; ++i ) {
		nBytes += _AlignUp( paLevels[i].nBytes );
	}
	FVkFrameData_t From;
	const VkCommandBuffer hCommands = _Begin( nBytes, &From );
	if( !hCommands ) {
		return false;
	}

	VkBufferImageCopy aRegions[_MAX_LEVELS] = {};
	u32 nAt = 0;
	for( u32 i = 0; i < nLevels; ++i ) {
		std::memcpy( (u8 *)From.pData + nAt, paLevels[i].pPixels, paLevels[i].nBytes );
		aRegions[i].bufferOffset = From.nOffset + nAt;
		aRegions[i].imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, i, 0, 1 };
		aRegions[i].imageExtent = { FMATH_MAX( 1u, Image.Desc.Size.width >> i ), FMATH_MAX( 1u, Image.Desc.Size.height >> i ), 1 };
		nAt += _AlignUp( paLevels[i].nBytes );
	}

	constexpr VkImageLayout _COPY_TO = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	_ImageBarrier( hCommands, Image, VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, _COPY_TO );
	vkCmdCopyBufferToImage( hCommands, From.hBuffer, Image.hImage, _COPY_TO, nLevels, aRegions );
	_ImageBarrier( hCommands, Image, _COPY_TO, VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
				   VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL );
	return true;
}
