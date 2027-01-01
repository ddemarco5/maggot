//////////////////////////////////////////////////////////////////////////////////////
// fvk_frame.cpp - The picture that the game draws, from its first command to the window.
//
// The processor can be one frame ahead of the graphics card. There are two sets of what a frame
// needs, and the processor waits when the card still uses the one that is next.
//////////////////////////////////////////////////////////////////////////////////////

#include "fvk_frame.h"

#include <cstring>

#include "fmath.h"
#include "fvid.h"
#include "fvk_swapchain.h"
#include "fwindow.h"


namespace {

constexpr u32 _FRAMES_IN_FLIGHT = 2;

// The order of the colours is the one that screenshots have.
constexpr VkFormat _COLOR_FORMAT = VK_FORMAT_B8G8R8A8_UNORM;
constexpr u32 _PIXEL_BYTES = 4;

constexpr VkImageLayout _COLOR_LAYOUT = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
constexpr VkImageLayout _DEPTH_LAYOUT = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
constexpr VkImageAspectFlags _DEPTH_ASPECT = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;

struct Frame_t {
	VkCommandPool hPool;
	VkCommandBuffer hCommands;
	VkFence hDone;					// Signalled when the card has finished the commands
	VkSemaphore hImageReady;		// The window's image can be written
};

struct Image_t {
	VkImage hImage;
	VkImageView hView;
	VmaAllocation hMemory;
};

// What a step of the card's work does with memory. A barrier goes between two of them.
struct Use_t {
	VkPipelineStageFlags2 nStages;
	VkAccessFlags2 nAccess;
};
constexpr Use_t _USE_NOTHING = { VK_PIPELINE_STAGE_2_NONE, VK_ACCESS_2_NONE };
constexpr Use_t _USE_DRAW = { VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
							  VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT };
constexpr Use_t _USE_DEPTH = { VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
							   VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT };
constexpr Use_t _USE_COPY_FROM = { VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT };
constexpr Use_t _USE_COPY_TO = { VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT };
constexpr Use_t _USE_PROCESSOR = { VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT };

Frame_t _aFrames[_FRAMES_IN_FLIGHT];
u32 _nFrame;
bool _bRecording;					// The frame has commands that weren't sent yet
bool _bDrawing;						// Between vkCmdBeginRendering and vkCmdEndRendering
bool _bNewPicture;					// Nothing was ever drawn in it
bool _bLost;						// An error that this doesn't recover from

VkExtent2D _Size;
Image_t _Color, _Depth;
VkFormat _nDepthFormat;

// Clears of the whole picture wait here until something is drawn. The card does them faster at
// that point than on their own.
FVkClear_t _Waiting;

VkBuffer _hReadBuffer;				// For screenshots. The processor can read it
VmaAllocation _hReadMemory;
void *_pReadMemory;

VkExtent2D _PlacedIn;				// The size of the window that _Placed is for
FWindowPicture_t _Placed;


bool _CheckOrLose( VkResult nResult, cchar *pszWhat ) {
	if( fvk_Check( nResult, pszWhat ) ) {
		return true;
	}
	_bLost = true;
	return false;
}


void _ImageBarrier( VkCommandBuffer hCommands, VkImage hImage, VkImageAspectFlags nAspects, const Use_t &Before, VkImageLayout nOldLayout,
					const Use_t &After, VkImageLayout nNewLayout ) {
	VkImageMemoryBarrier2 Barrier = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2 };
	Barrier.srcStageMask = Before.nStages;
	Barrier.srcAccessMask = Before.nAccess;
	Barrier.dstStageMask = After.nStages;
	Barrier.dstAccessMask = After.nAccess;
	Barrier.oldLayout = nOldLayout;
	Barrier.newLayout = nNewLayout;
	Barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	Barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	Barrier.image = hImage;
	Barrier.subresourceRange = { nAspects, 0, 1, 0, 1 };

	VkDependencyInfo Info = { VK_STRUCTURE_TYPE_DEPENDENCY_INFO };
	Info.imageMemoryBarrierCount = 1;
	Info.pImageMemoryBarriers = &Barrier;
	vkCmdPipelineBarrier2( hCommands, &Info );
}


bool _MakeImage( VkFormat nFormat, VkImageUsageFlags nUsage, VkImageAspectFlags nAspects, Image_t *pImage ) {
	VkImageCreateInfo Info = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
	Info.imageType = VK_IMAGE_TYPE_2D;
	Info.format = nFormat;
	Info.extent = { _Size.width, _Size.height, 1 };
	Info.mipLevels = 1;
	Info.arrayLayers = 1;
	Info.samples = VK_SAMPLE_COUNT_1_BIT;
	Info.tiling = VK_IMAGE_TILING_OPTIMAL;
	Info.usage = nUsage;
	Info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	Info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

	// Drivers like the pictures that are drawn to in memory of their own.
	VmaAllocationCreateInfo Memory = {};
	Memory.usage = VMA_MEMORY_USAGE_AUTO;
	Memory.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
	if( !fvk_Check( vmaCreateImage( FVk_Device.hAllocator, &Info, &Memory, &pImage->hImage, &pImage->hMemory, nullptr ), "vmaCreateImage" ) ) {
		return false;
	}

	VkImageViewCreateInfo View = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
	View.image = pImage->hImage;
	View.viewType = VK_IMAGE_VIEW_TYPE_2D;
	View.format = nFormat;
	View.subresourceRange = { nAspects, 0, 1, 0, 1 };
	return fvk_Check( vkCreateImageView( FVk_Device.hDevice, &View, nullptr, &pImage->hView ), "vkCreateImageView" );
}

void _DestroyImage( Image_t *pImage ) {
	vkDestroyImageView( FVk_Device.hDevice, pImage->hView, nullptr );
	vmaDestroyImage( FVk_Device.hAllocator, pImage->hImage, pImage->hMemory );
	*pImage = {};
}


// 24 bits for depth, like the Xbox and Direct3D 9, if the card has it. AMD's don't, and then 32 bits
// are always there.
VkFormat _PickDepthFormat( void ) {
	VkFormatProperties Properties;
	vkGetPhysicalDeviceFormatProperties( FVk_Device.hCard, VK_FORMAT_D24_UNORM_S8_UINT, &Properties );
	const bool b24Bits = ( Properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT ) != 0;
	return b24Bits ? VK_FORMAT_D24_UNORM_S8_UINT : VK_FORMAT_D32_SFLOAT_S8_UINT;
}


bool _MakePicture( void ) {
	_Size = { FVid_Mode.nPixelsAcross, FVid_Mode.nPixelsDown };
	_nDepthFormat = _PickDepthFormat();
	if( !_MakeImage( _COLOR_FORMAT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT, &_Color ) ||
		!_MakeImage( _nDepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, _DEPTH_ASPECT, &_Depth ) ) {
		return false;
	}
	_bNewPicture = true;
	_Waiting = { true, true, true, {}, { 1.0f, 0 } };
	return true;
}


bool _MakeReadBuffer( void ) {
	VkBufferCreateInfo Info = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
	Info.size = (VkDeviceSize)_Size.width * _Size.height * _PIXEL_BYTES;
	Info.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
	Info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	VmaAllocationCreateInfo Memory = {};
	Memory.usage = VMA_MEMORY_USAGE_AUTO;
	Memory.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
	VmaAllocationInfo Made;
	if( !fvk_Check( vmaCreateBuffer( FVk_Device.hAllocator, &Info, &Memory, &_hReadBuffer, &_hReadMemory, &Made ), "vmaCreateBuffer" ) ) {
		return false;
	}
	_pReadMemory = Made.pMappedData;
	return true;
}


bool _MakeFrame( Frame_t *pFrame ) {
	VkCommandPoolCreateInfo Pool = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
	Pool.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
	Pool.queueFamilyIndex = FVk_Device.nQueueFamily;
	if( !fvk_Check( vkCreateCommandPool( FVk_Device.hDevice, &Pool, nullptr, &pFrame->hPool ), "vkCreateCommandPool" ) ) {
		return false;
	}

	VkCommandBufferAllocateInfo Commands = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
	Commands.commandPool = pFrame->hPool;
	Commands.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	Commands.commandBufferCount = 1;
	VkFenceCreateInfo Fence = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
	Fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
	const VkSemaphoreCreateInfo Semaphore = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
	return fvk_Check( vkAllocateCommandBuffers( FVk_Device.hDevice, &Commands, &pFrame->hCommands ), "vkAllocateCommandBuffers" ) &&
		   fvk_Check( vkCreateFence( FVk_Device.hDevice, &Fence, nullptr, &pFrame->hDone ), "vkCreateFence" ) &&
		   fvk_Check( vkCreateSemaphore( FVk_Device.hDevice, &Semaphore, nullptr, &pFrame->hImageReady ), "vkCreateSemaphore" );
}


// Waits until the card has done all commands of this frame that were sent.
bool _WaitForFrame( const Frame_t &Frame ) {
	return _CheckOrLose( vkWaitForFences( FVk_Device.hDevice, 1, &Frame.hDone, VK_TRUE, UINT64_MAX ), "vkWaitForFences" );
}


// Where the commands of this frame go. NULL if the renderer can't draw any more.
VkCommandBuffer _GetCommands( void ) {
	if( _bLost ) {
		return VK_NULL_HANDLE;
	}
	const Frame_t &Frame = _aFrames[_nFrame];
	if( _bRecording ) {
		return Frame.hCommands;
	}

	VkCommandBufferBeginInfo Info = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
	Info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	if( !_WaitForFrame( Frame ) ||
		!_CheckOrLose( vkResetCommandPool( FVk_Device.hDevice, Frame.hPool, 0 ), "vkResetCommandPool" ) ||
		!_CheckOrLose( vkBeginCommandBuffer( Frame.hCommands, &Info ), "vkBeginCommandBuffer" ) ) {
		return VK_NULL_HANDLE;
	}
	_bRecording = true;
	return Frame.hCommands;
}


// Sends the commands. If there is an image of the window, they wait until it can be written, and
// signal when it is finished.
bool _Send( const FVkWindowImage_t *pImage ) {
	const Frame_t &Frame = _aFrames[_nFrame];
	_bRecording = false;
	if( !_CheckOrLose( vkEndCommandBuffer( Frame.hCommands ), "vkEndCommandBuffer" ) ||
		!_CheckOrLose( vkResetFences( FVk_Device.hDevice, 1, &Frame.hDone ), "vkResetFences" ) ) {
		return false;
	}

	VkCommandBufferSubmitInfo Commands = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO };
	Commands.commandBuffer = Frame.hCommands;
	VkSubmitInfo2 Info = { VK_STRUCTURE_TYPE_SUBMIT_INFO_2 };
	Info.commandBufferInfoCount = 1;
	Info.pCommandBufferInfos = &Commands;

	VkSemaphoreSubmitInfo Wait = { VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO };
	VkSemaphoreSubmitInfo Signal = { VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO };
	if( pImage ) {
		Wait.semaphore = Frame.hImageReady;
		Wait.stageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
		Signal.semaphore = pImage->hDrawn;
		Signal.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
		Info.waitSemaphoreInfoCount = 1;
		Info.pWaitSemaphoreInfos = &Wait;
		Info.signalSemaphoreInfoCount = 1;
		Info.pSignalSemaphoreInfos = &Signal;
	}
	return _CheckOrLose( vkQueueSubmit2( FVk_Device.hQueue, 1, &Info, Frame.hDone ), "vkQueueSubmit2" );
}


VkAttachmentLoadOp _GetLoadOp( bool bClear ) {
	return bClear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
}

void _BeginDrawing( VkCommandBuffer hCommands ) {
	if( _bDrawing ) {
		return;
	}

	// After whatever was drawn before, in this frame or the last one
	_ImageBarrier( hCommands, _Color.hImage, VK_IMAGE_ASPECT_COLOR_BIT,
				   _bNewPicture ? _USE_NOTHING : _USE_DRAW, _bNewPicture ? VK_IMAGE_LAYOUT_UNDEFINED : _COLOR_LAYOUT, _USE_DRAW, _COLOR_LAYOUT );
	_ImageBarrier( hCommands, _Depth.hImage, _DEPTH_ASPECT,
				   _bNewPicture ? _USE_NOTHING : _USE_DEPTH, _bNewPicture ? VK_IMAGE_LAYOUT_UNDEFINED : _DEPTH_LAYOUT, _USE_DEPTH, _DEPTH_LAYOUT );
	_bNewPicture = false;

	VkRenderingAttachmentInfo Color = { VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
	Color.imageView = _Color.hView;
	Color.imageLayout = _COLOR_LAYOUT;
	Color.loadOp = _GetLoadOp( _Waiting.bColor );
	Color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	Color.clearValue.color = _Waiting.Color;

	VkRenderingAttachmentInfo Depth = { VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
	Depth.imageView = _Depth.hView;
	Depth.imageLayout = _DEPTH_LAYOUT;
	Depth.loadOp = _GetLoadOp( _Waiting.bDepth );
	Depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	Depth.clearValue.depthStencil = _Waiting.DepthStencil;
	VkRenderingAttachmentInfo Stencil = Depth;
	Stencil.loadOp = _GetLoadOp( _Waiting.bStencil );

	VkRenderingInfo Info = { VK_STRUCTURE_TYPE_RENDERING_INFO };
	Info.renderArea.extent = _Size;
	Info.layerCount = 1;
	Info.colorAttachmentCount = 1;
	Info.pColorAttachments = &Color;
	Info.pDepthAttachment = &Depth;
	Info.pStencilAttachment = &Stencil;
	vkCmdBeginRendering( hCommands, &Info );
	_bDrawing = true;
	_Waiting = {};
}


// Also does the clears that nothing was drawn after.
void _EndDrawing( VkCommandBuffer hCommands ) {
	if( _Waiting.bColor || _Waiting.bDepth || _Waiting.bStencil ) {
		_BeginDrawing( hCommands );
	}
	if( _bDrawing ) {
		vkCmdEndRendering( hCommands );
		_bDrawing = false;
	}
}


// The picture is as large as it can be in the window without changing its shape.
void _PlacePicture( VkExtent2D Window ) {
	if( Window.width == _PlacedIn.width && Window.height == _PlacedIn.height ) {
		return;
	}
	_PlacedIn = Window;

	const f32 fScale = FMATH_MIN( (f32)Window.width / (f32)_Size.width, (f32)Window.height / (f32)_Size.height );
	_Placed = {};
	_Placed.nBackWidth = Window.width;
	_Placed.nBackHeight = Window.height;
	_Placed.nWidth = FMATH_MAX( 1u, FMATH_MIN( (u32)( (f32)_Size.width * fScale + 0.5f ), Window.width ) );
	_Placed.nHeight = FMATH_MAX( 1u, FMATH_MIN( (u32)( (f32)_Size.height * fScale + 0.5f ), Window.height ) );
	_Placed.nLeft = (s32)( Window.width - _Placed.nWidth ) / 2;
	_Placed.nTop = (s32)( Window.height - _Placed.nHeight ) / 2;
	_Placed.nRenderWidth = _Size.width;
	_Placed.nRenderHeight = _Size.height;
	fwindow_SetPicture( &_Placed );
}


void _CopyToWindow( VkCommandBuffer hCommands, const FVkWindowImage_t &Image ) {
	constexpr VkImageLayout _FROM = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
	constexpr VkImageLayout _TO = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	constexpr VkImageAspectFlags _ASPECT = VK_IMAGE_ASPECT_COLOR_BIT;

	// The commands wait for the window's image at the stage of copies, so the barrier starts there too.
	constexpr Use_t _USE_WAIT = { VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_NONE };
	_PlacePicture( Image.Size );
	_ImageBarrier( hCommands, _Color.hImage, _ASPECT, _USE_DRAW, _COLOR_LAYOUT, _USE_COPY_FROM, _FROM );
	_ImageBarrier( hCommands, Image.hImage, _ASPECT, _USE_WAIT, VK_IMAGE_LAYOUT_UNDEFINED, _USE_COPY_TO, _TO );

	if( _Placed.nWidth != Image.Size.width || _Placed.nHeight != Image.Size.height ) {
		// Black bars
		const VkClearColorValue Black = {};
		const VkImageSubresourceRange All = { _ASPECT, 0, 1, 0, 1 };
		vkCmdClearColorImage( hCommands, Image.hImage, _TO, &Black, 1, &All );
		_ImageBarrier( hCommands, Image.hImage, _ASPECT, _USE_COPY_TO, _TO, _USE_COPY_TO, _TO );
	}

	VkImageBlit2 Region = { VK_STRUCTURE_TYPE_IMAGE_BLIT_2 };
	Region.srcSubresource = { _ASPECT, 0, 0, 1 };
	Region.srcOffsets[1] = { (s32)_Size.width, (s32)_Size.height, 1 };
	Region.dstSubresource = { _ASPECT, 0, 0, 1 };
	Region.dstOffsets[0] = { _Placed.nLeft, _Placed.nTop, 0 };
	Region.dstOffsets[1] = { _Placed.nLeft + (s32)_Placed.nWidth, _Placed.nTop + (s32)_Placed.nHeight, 1 };
	VkBlitImageInfo2 Info = { VK_STRUCTURE_TYPE_BLIT_IMAGE_INFO_2 };
	Info.srcImage = _Color.hImage;
	Info.srcImageLayout = _FROM;
	Info.dstImage = Image.hImage;
	Info.dstImageLayout = _TO;
	Info.regionCount = 1;
	Info.pRegions = &Region;
	Info.filter = VK_FILTER_LINEAR;
	vkCmdBlitImage2( hCommands, &Info );

	_ImageBarrier( hCommands, _Color.hImage, _ASPECT, _USE_COPY_FROM, _FROM, _USE_DRAW, _COLOR_LAYOUT );
	_ImageBarrier( hCommands, Image.hImage, _ASPECT, _USE_COPY_TO, _TO, _USE_NOTHING, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR );
}

}	// namespace


bool fvk_frame_Create( bool bVsync ) {
	bool bOK = fvk_swapchain_Create( bVsync ) && _MakePicture() && _MakeReadBuffer();
	for( Frame_t &Frame : _aFrames ) {
		bOK = bOK && _MakeFrame( &Frame );
	}
	if( !bOK ) {
		fvk_frame_Destroy();
		return false;
	}

	// The mouse needs to know this before the first picture is shown.
	VkExtent2D Window;
	fwindow_GetSize( &Window.width, &Window.height );
	if( Window.width && Window.height ) {
		_PlacePicture( Window );
	}
	return true;
}


void fvk_frame_Destroy( void ) {
	vkDeviceWaitIdle( FVk_Device.hDevice );
	for( Frame_t &Frame : _aFrames ) {
		vkDestroyCommandPool( FVk_Device.hDevice, Frame.hPool, nullptr );		// And its commands
		vkDestroyFence( FVk_Device.hDevice, Frame.hDone, nullptr );
		vkDestroySemaphore( FVk_Device.hDevice, Frame.hImageReady, nullptr );
		Frame = {};
	}
	vmaDestroyBuffer( FVk_Device.hAllocator, _hReadBuffer, _hReadMemory );
	_hReadBuffer = VK_NULL_HANDLE;
	_hReadMemory = VK_NULL_HANDLE;
	_pReadMemory = nullptr;
	_DestroyImage( &_Color );
	_DestroyImage( &_Depth );
	fvk_swapchain_Destroy();

	_nFrame = 0;
	_bRecording = _bDrawing = _bNewPicture = _bLost = false;
	_Waiting = {};
	_PlacedIn = {};
}


void fvk_frame_Clear( const FVkClear_t &Clear, VkRect2D Area ) {
	// A viewport can stick out of the picture.
	if( Area.offset.x >= (s32)_Size.width || Area.offset.y >= (s32)_Size.height ) {
		return;
	}
	Area.extent.width = FMATH_MIN( Area.extent.width, _Size.width - (u32)Area.offset.x );
	Area.extent.height = FMATH_MIN( Area.extent.height, _Size.height - (u32)Area.offset.y );
	if( !Area.extent.width || !Area.extent.height ) {
		return;
	}

	const bool bWhole = Area.extent.width == _Size.width && Area.extent.height == _Size.height;
	if( bWhole && !_bDrawing ) {
		if( Clear.bColor ) {
			_Waiting.bColor = true;
			_Waiting.Color = Clear.Color;
		}
		if( Clear.bDepth ) {
			_Waiting.bDepth = true;
			_Waiting.DepthStencil.depth = Clear.DepthStencil.depth;
		}
		if( Clear.bStencil ) {
			_Waiting.bStencil = true;
			_Waiting.DepthStencil.stencil = Clear.DepthStencil.stencil;
		}
		return;
	}

	VkClearAttachment aAttachments[2] = {};
	u32 nAttachments = 0;
	if( Clear.bColor ) {
		VkClearAttachment &Color = aAttachments[nAttachments++];
		Color.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		Color.clearValue.color = Clear.Color;
	}
	if( Clear.bDepth || Clear.bStencil ) {
		VkClearAttachment &Depth = aAttachments[nAttachments++];
		Depth.aspectMask = ( Clear.bDepth ? VK_IMAGE_ASPECT_DEPTH_BIT : 0 ) | ( Clear.bStencil ? VK_IMAGE_ASPECT_STENCIL_BIT : 0 );
		Depth.clearValue.depthStencil = Clear.DepthStencil;
	}
	VkCommandBuffer hCommands = nAttachments ? _GetCommands() : VK_NULL_HANDLE;
	if( !hCommands ) {
		return;
	}
	_BeginDrawing( hCommands );
	const VkClearRect Rect = { Area, 0, 1 };
	vkCmdClearAttachments( hCommands, nAttachments, aAttachments, 1, &Rect );
}


bool fvk_frame_Show( void ) {
	VkCommandBuffer hCommands = _GetCommands();
	if( !hCommands ) {
		return false;
	}
	_EndDrawing( hCommands );

	FVkWindowImage_t Image;
	const VkResult nResult = fvk_swapchain_Acquire( _aFrames[_nFrame].hImageReady, &Image );
	const bool bShow = ( nResult == VK_SUCCESS );
	if( !bShow && nResult != VK_NOT_READY ) {
		_bLost = true;
		return false;
	}
	if( bShow ) {
		_CopyToWindow( hCommands, Image );
	}
	if( !_Send( bShow ? &Image : nullptr ) ) {
		return false;
	}
	if( bShow && !fvk_swapchain_Present( Image ) ) {
		_bLost = true;
		return false;
	}
	_nFrame = ( _nFrame + 1 ) % _FRAMES_IN_FLIGHT;
	return true;
}


bool fvk_frame_ReadPicture( void *pPixels, u32 nBytes ) {
	FASSERT( nBytes == _Size.width * _Size.height * _PIXEL_BYTES );
	VkCommandBuffer hCommands = _GetCommands();
	if( !hCommands ) {
		return false;
	}
	_EndDrawing( hCommands );

	constexpr VkImageLayout _FROM = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
	_ImageBarrier( hCommands, _Color.hImage, VK_IMAGE_ASPECT_COLOR_BIT, _USE_DRAW, _COLOR_LAYOUT, _USE_COPY_FROM, _FROM );
	VkBufferImageCopy Region = {};
	Region.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
	Region.imageExtent = { _Size.width, _Size.height, 1 };
	vkCmdCopyImageToBuffer( hCommands, _Color.hImage, _FROM, _hReadBuffer, 1, &Region );
	_ImageBarrier( hCommands, _Color.hImage, VK_IMAGE_ASPECT_COLOR_BIT, _USE_COPY_FROM, _FROM, _USE_DRAW, _COLOR_LAYOUT );

	VkMemoryBarrier2 Barrier = { VK_STRUCTURE_TYPE_MEMORY_BARRIER_2 };
	Barrier.srcStageMask = _USE_COPY_TO.nStages;
	Barrier.srcAccessMask = _USE_COPY_TO.nAccess;
	Barrier.dstStageMask = _USE_PROCESSOR.nStages;
	Barrier.dstAccessMask = _USE_PROCESSOR.nAccess;
	VkDependencyInfo Info = { VK_STRUCTURE_TYPE_DEPENDENCY_INFO };
	Info.memoryBarrierCount = 1;
	Info.pMemoryBarriers = &Barrier;
	vkCmdPipelineBarrier2( hCommands, &Info );

	// The rest of the frame goes into the same commands, once the card is done with them.
	if( !_Send( nullptr ) || !_WaitForFrame( _aFrames[_nFrame] ) ||
		!_CheckOrLose( vmaInvalidateAllocation( FVk_Device.hAllocator, _hReadMemory, 0, VK_WHOLE_SIZE ), "vmaInvalidateAllocation" ) ) {
		return false;
	}
	std::memcpy( pPixels, _pReadMemory, nBytes );
	return true;
}
