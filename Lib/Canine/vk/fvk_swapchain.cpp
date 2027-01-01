//////////////////////////////////////////////////////////////////////////////////////
// fvk_swapchain.cpp - The images that the window shows, one after the other.
//////////////////////////////////////////////////////////////////////////////////////

#include "fvk_swapchain.h"

#include <algorithm>
#include <vector>

#include <vulkan/vk_enum_string_helper.h>


namespace {

bool _bVsync;
VkSwapchainKHR _hSwapchain;		// None while the window has no size
VkExtent2D _Size;
bool _bOutdated;				// The window has changed

struct Image_t {
	VkImage hImage;

	// Each image has its own, because only getting the same image again tells that the
	// window is done with it.
	VkSemaphore hDrawn;
};
std::vector<Image_t> _Images;


// Colours go to the screen as they are, as in Direct3D 9, so this isn't one of the sRGB formats.
bool _PickFormat( VkSurfaceFormatKHR *pFormat ) {
	u32 nCount = 0;
	vkGetPhysicalDeviceSurfaceFormatsKHR( FVk_Device.hCard, FVk_Device.hSurface, &nCount, nullptr );
	std::vector<VkSurfaceFormatKHR> Formats( nCount );
	vkGetPhysicalDeviceSurfaceFormatsKHR( FVk_Device.hCard, FVk_Device.hSurface, &nCount, Formats.data() );

	for( VkFormat nWanted : { VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM } ) {
		for( const VkSurfaceFormatKHR &Format : Formats ) {
			if( Format.format == nWanted && Format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR ) {
				*pFormat = Format;
				return true;
			}
		}
	}
	DEVPRINTF( "fvk: The window has no format with 8 bits per colour.\n" );
	return false;
}


// Without vsync, a new picture replaces the old one at once, or else at the next refresh. Waiting
// for each refresh is the one that always exists.
VkPresentModeKHR _PickPresentMode( void ) {
	if( !_bVsync ) {
		u32 nCount = 0;
		vkGetPhysicalDeviceSurfacePresentModesKHR( FVk_Device.hCard, FVk_Device.hSurface, &nCount, nullptr );
		std::vector<VkPresentModeKHR> Modes( nCount );
		vkGetPhysicalDeviceSurfacePresentModesKHR( FVk_Device.hCard, FVk_Device.hSurface, &nCount, Modes.data() );
		for( VkPresentModeKHR nWanted : { VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR } ) {
			if( std::find( Modes.begin(), Modes.end(), nWanted ) != Modes.end() ) {
				return nWanted;
			}
		}
	}
	return VK_PRESENT_MODE_FIFO_KHR;
}


void _DestroySwapchain( VkSwapchainKHR hSwapchain ) {
	for( const Image_t &Image : _Images ) {
		vkDestroySemaphore( FVk_Device.hDevice, Image.hDrawn, nullptr );
	}
	_Images.clear();
	vkDestroySwapchainKHR( FVk_Device.hDevice, hSwapchain, nullptr );
}


bool _FillImages( void ) {
	u32 nCount = 0;
	vkGetSwapchainImagesKHR( FVk_Device.hDevice, _hSwapchain, &nCount, nullptr );
	std::vector<VkImage> Images( nCount );
	if( !fvk_Check( vkGetSwapchainImagesKHR( FVk_Device.hDevice, _hSwapchain, &nCount, Images.data() ), "vkGetSwapchainImagesKHR" ) ) {
		return false;
	}
	for( VkImage hImage : Images ) {
		Image_t Image = { hImage, VK_NULL_HANDLE };
		const VkSemaphoreCreateInfo Info = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
		if( !fvk_Check( vkCreateSemaphore( FVk_Device.hDevice, &Info, nullptr, &Image.hDrawn ), "vkCreateSemaphore" ) ) {
			return false;
		}
		_Images.push_back( Image );
	}
	return true;
}


// Makes the swap chain, or makes it again. It is no error if the window has no size.
bool _MakeSwapchain( void ) {
	VkSurfaceCapabilitiesKHR Window;
	if( !fvk_Check( vkGetPhysicalDeviceSurfaceCapabilitiesKHR( FVk_Device.hCard, FVk_Device.hSurface, &Window ),
					"vkGetPhysicalDeviceSurfaceCapabilitiesKHR" ) ) {
		return false;
	}

	// The old images may still be in use.
	vkDeviceWaitIdle( FVk_Device.hDevice );
	const VkSwapchainKHR hOld = _hSwapchain;
	_hSwapchain = VK_NULL_HANDLE;
	_Size = Window.currentExtent;
	_bOutdated = false;
	if( _Size.width == 0 || _Size.height == 0 ) {
		_DestroySwapchain( hOld );
		return true;
	}

	VkSurfaceFormatKHR Format;
	if( !_PickFormat( &Format ) ) {
		_DestroySwapchain( hOld );
		return false;
	}
	const VkPresentModeKHR nMode = _PickPresentMode();

	// One more than the window needs, so that there is one to draw to while it shows the others.
	u32 nImages = Window.minImageCount + 1;
	if( Window.maxImageCount && nImages > Window.maxImageCount ) {
		nImages = Window.maxImageCount;
	}

	VkSwapchainCreateInfoKHR Info = { VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
	Info.surface = FVk_Device.hSurface;
	Info.minImageCount = nImages;
	Info.imageFormat = Format.format;
	Info.imageColorSpace = Format.colorSpace;
	Info.imageExtent = _Size;
	Info.imageArrayLayers = 1;
	Info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
	Info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	Info.preTransform = Window.currentTransform;
	Info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	Info.presentMode = nMode;
	Info.clipped = VK_TRUE;
	Info.oldSwapchain = hOld;
	const VkResult nResult = vkCreateSwapchainKHR( FVk_Device.hDevice, &Info, nullptr, &_hSwapchain );
	_DestroySwapchain( hOld );
	if( !fvk_Check( nResult, "vkCreateSwapchainKHR" ) ) {
		_hSwapchain = VK_NULL_HANDLE;
		return false;
	}
	if( !_FillImages() ) {
		_bOutdated = true;
		return false;
	}
	DEVPRINTF( "fvk: %u images of %ux%u for the window, %s.\n", (u32)_Images.size(), _Size.width, _Size.height, string_VkPresentModeKHR( nMode ) );
	return true;
}

}	// namespace


bool fvk_swapchain_Create( bool bVsync ) {
	_bVsync = bVsync;
	return _MakeSwapchain();
}


void fvk_swapchain_Destroy( void ) {
	_DestroySwapchain( _hSwapchain );
	_hSwapchain = VK_NULL_HANDLE;
	_Size = {};
	_bOutdated = false;
}


VkResult fvk_swapchain_Acquire( VkSemaphore hReady, FVkWindowImage_t *pImage ) {
	// The window can change once more in between. The next frame tries again.
	for( u32 nTry = 0; nTry < 2; ++nTry ) {
		if( ( !_hSwapchain || _bOutdated ) && !_MakeSwapchain() ) {
			return VK_ERROR_UNKNOWN;
		}
		if( !_hSwapchain ) {
			return VK_NOT_READY;
		}

		u32 nIndex = 0;
		const VkResult nResult = vkAcquireNextImageKHR( FVk_Device.hDevice, _hSwapchain, UINT64_MAX, hReady, VK_NULL_HANDLE, &nIndex );
		if( nResult == VK_ERROR_OUT_OF_DATE_KHR ) {
			_bOutdated = true;
			continue;
		}
		if( nResult == VK_SUBOPTIMAL_KHR ) {
			_bOutdated = true;		// This image can still be shown.
		} else if( !fvk_Check( nResult, "vkAcquireNextImageKHR" ) ) {
			return nResult;
		}
		*pImage = { nIndex, _Images[nIndex].hImage, _Size, _Images[nIndex].hDrawn };
		return VK_SUCCESS;
	}
	return VK_NOT_READY;
}


bool fvk_swapchain_Present( const FVkWindowImage_t &Image ) {
	VkPresentInfoKHR Info = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
	Info.waitSemaphoreCount = 1;
	Info.pWaitSemaphores = &Image.hDrawn;
	Info.swapchainCount = 1;
	Info.pSwapchains = &_hSwapchain;
	Info.pImageIndices = &Image.nIndex;
	const VkResult nResult = vkQueuePresentKHR( FVk_Device.hQueue, &Info );
	if( nResult == VK_ERROR_OUT_OF_DATE_KHR || nResult == VK_SUBOPTIMAL_KHR ) {
		_bOutdated = true;
		return true;
	}
	return fvk_Check( nResult, "vkQueuePresentKHR" );
}
