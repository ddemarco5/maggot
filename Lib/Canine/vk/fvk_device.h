//////////////////////////////////////////////////////////////////////////////////////
// fvk_device.h - Vulkan, the graphics card, and the memory on it.
//
// Files of the renderer that call Vulkan include this. volk loads Vulkan's functions when the
// program runs, so nothing links with vulkan-1.lib.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FVK_DEVICE_H_
#define _FVK_DEVICE_H_ 1

#include "fvk.h"

#define VK_USE_PLATFORM_WIN32_KHR
#include <Volk/volk.h>

// Vulkan Memory Allocator gets Vulkan's functions from volk.
#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 0
#include <vma/vk_mem_alloc.h>


struct FVkDevice_t {
	VkPhysicalDevice hCard;
	VkDevice hDevice;
	VkSurfaceKHR hSurface;		// The window, for Vulkan
	VmaAllocator hAllocator;

	// Everything is done by one queue, which can draw, copy, and show the picture.
	VkQueue hQueue;
	u32 nQueueFamily;

	// What not every card can do
	bool bPixelLines;			// Lines that cover the same pixels as Direct3D's
	bool bFillModes;			// Triangles as lines or points
	bool bAnisotropy;			// Anisotropic filtering of textures
};

// Set from fvk_device_Create to fvk_device_Destroy.
extern FVkDevice_t FVk_Device;


// Why this PC can't use the renderer, for the player, or NULL. Starts Vulkan the first time.
extern cchar *fvk_device_GetProblem( void );

// For the window that is open now.
extern bool fvk_device_Create( void );
extern void fvk_device_Destroy( void );

// Stops Vulkan.
extern void fvk_device_Shutdown( void );

// Returns whether a function of Vulkan worked, and logs it if not. Some results, such as
// VK_SUBOPTIMAL_KHR, are neither: look at those first.
extern bool fvk_Check( VkResult nResult, cchar *pszWhat );

#endif
