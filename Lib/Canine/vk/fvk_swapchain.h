//////////////////////////////////////////////////////////////////////////////////////
// fvk_swapchain.h - The images that the window shows, one after the other.
//
// They always have the size of the window. When that changes, they are made again.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FVK_SWAPCHAIN_H_
#define _FVK_SWAPCHAIN_H_ 1

#include "fvk_device.h"


struct FVkWindowImage_t {
	u32 nIndex;
	VkImage hImage;
	VkExtent2D Size;
	VkSemaphore hDrawn;			// To signal when the image is finished
};

extern bool fvk_swapchain_Create( bool bVsync );
extern void fvk_swapchain_Destroy( void );

// The next image to fill. What is in it is undefined, and hReady is signalled when it can be
// written. VK_NOT_READY means that there is none now, for example while the window is minimized.
// hReady is only used with VK_SUCCESS. All other results are errors, and already logged.
extern VkResult fvk_swapchain_Acquire( VkSemaphore hReady, FVkWindowImage_t *pImage );

// Shows it, as soon as hDrawn is signalled. FALSE for an error, which is logged.
extern bool fvk_swapchain_Present( const FVkWindowImage_t &Image );

#endif
