//////////////////////////////////////////////////////////////////////////////////////
// fvk_device.cpp - Starts Vulkan and picks a graphics card.
//
// Vulkan itself starts once. What belongs to the card is made for each window, and goes
// with it, as in the Direct3D 9 renderer.
//
// A Debug build turns on Vulkan's validation layer if it is installed. It comes with the Vulkan
// SDK, only for 64-bit, and logs whatever the renderer does wrong.
//////////////////////////////////////////////////////////////////////////////////////

#include "fvk_device.h"

#include <cstring>
#include <string>
#include <vector>

#include <vulkan/vk_enum_string_helper.h>

#include "fvid.h"
#include "fwindow.h"


FVkDevice_t FVk_Device;


namespace {

// The renderer needs nothing newer, and every card with 1.3 has what it uses of that.
constexpr u32 _VULKAN_VERSION = VK_API_VERSION_1_3;

constexpr char _VALIDATION_LAYER[] = "VK_LAYER_KHRONOS_validation";

bool _bStarted;					// Also if that failed
std::string _sProblem;			// Empty if the renderer can be used
VkInstance _hInstance;
VkDebugUtilsMessengerEXT _hMessenger;
VkPhysicalDevice _hCard;
u32 _nQueueFamily;


std::string _GetVersionText( u32 nVersion ) {
	return std::to_string( VK_API_VERSION_MAJOR( nVersion ) ) + "." + std::to_string( VK_API_VERSION_MINOR( nVersion ) );
}


VKAPI_ATTR VkBool32 VKAPI_CALL _LogMessage( VkDebugUtilsMessageSeverityFlagBitsEXT nSeverity, VkDebugUtilsMessageTypeFlagsEXT nTypes,
											 const VkDebugUtilsMessengerCallbackDataEXT *pData, void *pUser ) {
	const bool bError = ( nSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT ) != 0;
	DEVPRINTF( "fvk: validation %s:\n", bError ? "error" : "warning" );

	// These can be longer than the log takes at once.
	constexpr size_t _PIECE = 200;
	const std::string sMessage = pData->pMessage;
	for( size_t nAt = 0; nAt < sMessage.size(); nAt += _PIECE ) {
		DEVPRINTF( "  %s\n", sMessage.substr( nAt, _PIECE ).c_str() );
	}
	return VK_FALSE;
}


bool _HasValidationLayer( void ) {
	u32 nCount = 0;
	vkEnumerateInstanceLayerProperties( &nCount, nullptr );
	std::vector<VkLayerProperties> Layers( nCount );
	vkEnumerateInstanceLayerProperties( &nCount, Layers.data() );
	for( const VkLayerProperties &Layer : Layers ) {
		if( std::strcmp( Layer.layerName, _VALIDATION_LAYER ) == 0 ) {
			return true;
		}
	}
	return false;
}


VkResult _MakeInstance( void ) {
	VkApplicationInfo App = { VK_STRUCTURE_TYPE_APPLICATION_INFO };
	App.pApplicationName = "maggot";
	App.pEngineName = "Canine";
	App.apiVersion = _VULKAN_VERSION;

	std::vector<cchar *> Extensions = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME };
	VkInstanceCreateInfo Info = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
	Info.pApplicationInfo = &App;

#if FANG_DEBUG_BUILD
	VkDebugUtilsMessengerCreateInfoEXT Messenger = { VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT };
	Messenger.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
	Messenger.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
	Messenger.pfnUserCallback = _LogMessage;

	// Missing barriers are only looked for when asked.
	const VkBool32 bOn = VK_TRUE;
	const VkLayerSettingEXT Setting = { _VALIDATION_LAYER, "validate_sync", VK_LAYER_SETTING_TYPE_BOOL32_EXT, 1, &bOn };
	VkLayerSettingsCreateInfoEXT Settings = { VK_STRUCTURE_TYPE_LAYER_SETTINGS_CREATE_INFO_EXT };
	Settings.settingCount = 1;
	Settings.pSettings = &Setting;
	Settings.pNext = &Messenger;		// For messages about the instance itself

	cchar *pszLayer = _VALIDATION_LAYER;
	const bool bValidate = _HasValidationLayer();
	if( bValidate ) {
		Extensions.push_back( VK_EXT_DEBUG_UTILS_EXTENSION_NAME );
		Extensions.push_back( VK_EXT_LAYER_SETTINGS_EXTENSION_NAME );
		Info.enabledLayerCount = 1;
		Info.ppEnabledLayerNames = &pszLayer;
		Info.pNext = &Settings;
	}
#endif

	Info.enabledExtensionCount = (u32)Extensions.size();
	Info.ppEnabledExtensionNames = Extensions.data();
	const VkResult nResult = vkCreateInstance( &Info, nullptr, &_hInstance );
	if( nResult != VK_SUCCESS ) {
		_hInstance = VK_NULL_HANDLE;
		return nResult;
	}
	volkLoadInstance( _hInstance );

#if FANG_DEBUG_BUILD
	if( bValidate ) {
		fvk_Check( vkCreateDebugUtilsMessengerEXT( _hInstance, &Messenger, nullptr, &_hMessenger ), "vkCreateDebugUtilsMessengerEXT" );
	}
#endif
	return VK_SUCCESS;
}


bool _HasExtension( VkPhysicalDevice hCard, cchar *pszName ) {
	u32 nCount = 0;
	vkEnumerateDeviceExtensionProperties( hCard, nullptr, &nCount, nullptr );
	std::vector<VkExtensionProperties> Extensions( nCount );
	vkEnumerateDeviceExtensionProperties( hCard, nullptr, &nCount, Extensions.data() );
	for( const VkExtensionProperties &Extension : Extensions ) {
		if( std::strcmp( Extension.extensionName, pszName ) == 0 ) {
			return true;
		}
	}
	return false;
}


// Compressed textures, and one table for all textures (fvk_texture.cpp)
bool _CanReadTextures( VkPhysicalDevice hCard ) {
	VkPhysicalDeviceVulkan12Features Newer = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
	VkPhysicalDeviceFeatures2 Features = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &Newer };
	vkGetPhysicalDeviceFeatures2( hCard, &Features );
	return Features.features.textureCompressionBC && Features.features.shaderSampledImageArrayDynamicIndexing &&
		   Newer.descriptorBindingSampledImageUpdateAfterBind && Newer.descriptorBindingUpdateUnusedWhilePending &&
		   Newer.descriptorBindingPartiallyBound;
}


bool _FindQueueFamily( VkPhysicalDevice hCard, u32 *pnFamily ) {
	u32 nCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties( hCard, &nCount, nullptr );
	std::vector<VkQueueFamilyProperties> Families( nCount );
	vkGetPhysicalDeviceQueueFamilyProperties( hCard, &nCount, Families.data() );
	for( u32 i = 0; i < nCount; ++i ) {
		if( ( Families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT ) && vkGetPhysicalDeviceWin32PresentationSupportKHR( hCard, i ) ) {
			*pnFamily = i;
			return true;
		}
	}
	return false;
}


// A card of its own is faster than one in the processor.
u32 _GetRank( VkPhysicalDeviceType nType ) {
	switch( nType ) {
	case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:		return 4;
	case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:	return 3;
	case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:		return 2;
	default:										return 1;
	}
}


// Returns what is wrong if there is no card, and otherwise nothing. Of equal cards, the first one
// is taken: Windows puts the one that the player prefers there.
std::string _PickCard( void ) {
	u32 nCount = 0;
	vkEnumeratePhysicalDevices( _hInstance, &nCount, nullptr );
	std::vector<VkPhysicalDevice> Cards( nCount );
	vkEnumeratePhysicalDevices( _hInstance, &nCount, Cards.data() );

	u32 nBestRank = 0;
	std::string sWrong;
	for( VkPhysicalDevice hCard : Cards ) {
		VkPhysicalDeviceProperties Properties;
		vkGetPhysicalDeviceProperties( hCard, &Properties );
		const std::string sName = Properties.deviceName;

		u32 nFamily = 0;
		if( Properties.apiVersion < _VULKAN_VERSION ) {
			sWrong += sName + " has Vulkan " + _GetVersionText( Properties.apiVersion ) + ". ";
		} else if( !_HasExtension( hCard, VK_KHR_SWAPCHAIN_EXTENSION_NAME ) || !_FindQueueFamily( hCard, &nFamily ) ) {
			sWrong += sName + " can't show pictures in a window. ";
		} else if( !_CanReadTextures( hCard ) ) {
			sWrong += sName + " can't use the game's textures. ";
		} else if( _GetRank( Properties.deviceType ) > nBestRank ) {
			nBestRank = _GetRank( Properties.deviceType );
			_hCard = hCard;
			_nQueueFamily = nFamily;
		}
	}
	if( nBestRank ) {
		return {};
	}
	return sWrong.empty() ? "No graphics card with Vulkan was found. " : sWrong;
}


void _Start( void ) {
	_bStarted = true;

	std::string sWrong;
	if( volkInitialize() != VK_SUCCESS ) {
		sWrong = "Vulkan isn't installed. ";
	} else {
		const VkResult nResult = _MakeInstance();
		if( nResult == VK_ERROR_INCOMPATIBLE_DRIVER ) {
			sWrong = "No graphics card with Vulkan was found. ";
		} else if( nResult != VK_SUCCESS ) {
			sWrong = std::string( "Vulkan doesn't start (" ) + string_VkResult( nResult ) + "). ";
		} else {
			sWrong = _PickCard();
		}
	}

	if( !sWrong.empty() ) {
		_sProblem = "This version of the game needs a graphics card and a driver with Vulkan " + _GetVersionText( _VULKAN_VERSION ) +
					". " + sWrong + "A newer driver may help.";
	}
}


// Fills in what FVk_Device says about the card.
void _FindAbilities( void ) {
	VkPhysicalDeviceLineRasterizationFeaturesEXT Lines = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES_EXT };
	VkPhysicalDeviceFeatures2 Features = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2 };
	const bool bLineExtension = _HasExtension( _hCard, VK_EXT_LINE_RASTERIZATION_EXTENSION_NAME );
	if( bLineExtension ) {
		Features.pNext = &Lines;
	}
	vkGetPhysicalDeviceFeatures2( _hCard, &Features );
	FVk_Device.bPixelLines = bLineExtension && Lines.bresenhamLines;
	FVk_Device.bFillModes = Features.features.fillModeNonSolid != VK_FALSE;
	FVk_Device.bAnisotropy = Features.features.samplerAnisotropy != VK_FALSE;
}


bool _MakeDevice( void ) {
	_FindAbilities();

	const f32 fPriority = 1.0f;
	VkDeviceQueueCreateInfo Queue = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
	Queue.queueFamilyIndex = _nQueueFamily;
	Queue.queueCount = 1;
	Queue.pQueuePriorities = &fPriority;

	VkPhysicalDeviceVulkan13Features Features = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
	Features.dynamicRendering = VK_TRUE;
	Features.synchronization2 = VK_TRUE;
	Features.shaderDemoteToHelperInvocation = VK_TRUE;		// "discard" in shaders
	VkPhysicalDeviceFeatures OldFeatures = {};
	OldFeatures.fillModeNonSolid = FVk_Device.bFillModes;
	OldFeatures.samplerAnisotropy = FVk_Device.bAnisotropy;
	OldFeatures.textureCompressionBC = VK_TRUE;
	OldFeatures.shaderSampledImageArrayDynamicIndexing = VK_TRUE;
	VkPhysicalDeviceVulkan12Features Table = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
	Table.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
	Table.descriptorBindingUpdateUnusedWhilePending = VK_TRUE;
	Table.descriptorBindingPartiallyBound = VK_TRUE;
	Features.pNext = &Table;

	std::vector<cchar *> Extensions = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
	VkPhysicalDeviceLineRasterizationFeaturesEXT Lines = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES_EXT };
	if( FVk_Device.bPixelLines ) {
		Extensions.push_back( VK_EXT_LINE_RASTERIZATION_EXTENSION_NAME );
		Lines.bresenhamLines = VK_TRUE;
		Table.pNext = &Lines;
	}
	VkDeviceCreateInfo Info = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
	Info.pNext = &Features;
	Info.queueCreateInfoCount = 1;
	Info.pQueueCreateInfos = &Queue;
	Info.enabledExtensionCount = (u32)Extensions.size();
	Info.ppEnabledExtensionNames = Extensions.data();
	Info.pEnabledFeatures = &OldFeatures;
	if( !fvk_Check( vkCreateDevice( _hCard, &Info, nullptr, &FVk_Device.hDevice ), "vkCreateDevice" ) ) {
		FVk_Device.hDevice = VK_NULL_HANDLE;
		return false;
	}
	volkLoadDevice( FVk_Device.hDevice );
	vkGetDeviceQueue( FVk_Device.hDevice, _nQueueFamily, 0, &FVk_Device.hQueue );
	return true;
}


bool _MakeAllocator( void ) {
	VmaAllocatorCreateInfo Info = {};
	Info.instance = _hInstance;
	Info.physicalDevice = _hCard;
	Info.device = FVk_Device.hDevice;
	Info.vulkanApiVersion = _VULKAN_VERSION;

	// Memory comes in pieces of this size. The normal 256 MB would leave too little room in 32-bit, where
	// whatever the processor can write to takes addresses.
	Info.preferredLargeHeapBlockSize = 32 * 1024 * 1024;

	VmaVulkanFunctions Functions;
	if( !fvk_Check( vmaImportVulkanFunctionsFromVolk( &Info, &Functions ), "vmaImportVulkanFunctionsFromVolk" ) ) {
		return false;
	}
	Info.pVulkanFunctions = &Functions;
	return fvk_Check( vmaCreateAllocator( &Info, &FVk_Device.hAllocator ), "vmaCreateAllocator" );
}


bool _MakeSurface( void ) {
	VkWin32SurfaceCreateInfoKHR Info = { VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR };
	Info.hwnd = (HWND)fwindow_GetHandle();
	Info.hinstance = (HINSTANCE)FVid_Win.hInstance;
	if( !fvk_Check( vkCreateWin32SurfaceKHR( _hInstance, &Info, nullptr, &FVk_Device.hSurface ), "vkCreateWin32SurfaceKHR" ) ) {
		return false;
	}

	VkBool32 bSupported = VK_FALSE;
	if( !fvk_Check( vkGetPhysicalDeviceSurfaceSupportKHR( _hCard, _nQueueFamily, FVk_Device.hSurface, &bSupported ),
					"vkGetPhysicalDeviceSurfaceSupportKHR" ) ) {
		return false;
	}
	if( !bSupported ) {
		DEVPRINTF( "fvk: The graphics card can't draw in this window.\n" );
	}
	return bSupported != VK_FALSE;
}

}	// namespace


bool fvk_Check( VkResult nResult, cchar *pszWhat ) {
	if( nResult == VK_SUCCESS ) {
		return true;
	}
	DEVPRINTF( "fvk: %s failed: %s.\n", pszWhat, string_VkResult( nResult ) );
	return false;
}


cchar *fvk_device_GetProblem( void ) {
	if( !_bStarted ) {
		_Start();
	}
	return _sProblem.empty() ? nullptr : _sProblem.c_str();
}


bool fvk_device_Create( void ) {
	if( cchar *pszProblem = fvk_device_GetProblem() ) {
		DEVPRINTF( "fvk: %s\n", pszProblem );
		return false;
	}

	FVk_Device.hCard = _hCard;
	FVk_Device.nQueueFamily = _nQueueFamily;
	if( !_MakeSurface() || !_MakeDevice() || !_MakeAllocator() ) {
		fvk_device_Destroy();
		return false;
	}

	VkPhysicalDeviceDriverProperties Driver = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES };
	VkPhysicalDeviceProperties2 Properties = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &Driver };
	vkGetPhysicalDeviceProperties2( _hCard, &Properties );
	DEVPRINTF( "fvk: %s, driver %s %s, Vulkan %s, validation %s.\n", Properties.properties.deviceName, Driver.driverName, Driver.driverInfo,
			   _GetVersionText( Properties.properties.apiVersion ).c_str(), _hMessenger ? "on" : "off" );
	return true;
}


void fvk_device_Destroy( void ) {
	if( FVk_Device.hAllocator ) {
		vmaDestroyAllocator( FVk_Device.hAllocator );
	}
	if( FVk_Device.hDevice ) {
		vkDestroyDevice( FVk_Device.hDevice, nullptr );
	}
	if( FVk_Device.hSurface ) {
		vkDestroySurfaceKHR( _hInstance, FVk_Device.hSurface, nullptr );
	}
	FVk_Device = {};
}


void fvk_device_Shutdown( void ) {
	FASSERT( !FVk_Device.hDevice );
	if( _hMessenger ) {
		vkDestroyDebugUtilsMessengerEXT( _hInstance, _hMessenger, nullptr );
	}
	if( _hInstance ) {
		vkDestroyInstance( _hInstance, nullptr );
		volkFinalize();
	}
	_hMessenger = VK_NULL_HANDLE;
	_hInstance = VK_NULL_HANDLE;
	_hCard = VK_NULL_HANDLE;
	_sProblem.clear();
	_bStarted = false;
}
