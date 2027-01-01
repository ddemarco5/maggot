//////////////////////////////////////////////////////////////////////////////////////
// fvidmode_win.cpp - Canine's list of monitors and display modes, for Windows.
//
// What fvid.h calls a device is a monitor here, with the name of the graphics card it is
// connected to. Two monitors on one card have the same name and different ordinals. That is
// how Direct3D 9 listed them, and how ma_win.ini remembers one.
//////////////////////////////////////////////////////////////////////////////////////

#include "fvidmode.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <tuple>
#include <vector>

#include <windows.h>


namespace {

// Every mode has the same buffers. The renderer may have to settle for less.
constexpr u8 _COLOR_BITS = 32;
constexpr u8 _DEPTH_BITS = 24;
constexpr u8 _STENCIL_BITS = 8;

struct Size_t {
	u32 nWidth, nHeight;
	bool operator==( const Size_t & ) const = default;
};

// What a window can be, as long as the desktop is larger
constexpr Size_t _WINDOW_SIZES[] = {
	{ 320, 200 }, { 320, 240 }, { 400, 300 }, { 480, 360 }, { 512, 384 }, { 640, 400 }, { 640, 480 },
	{ 720, 480 }, { 720, 576 }, { 800, 600 }, { 960, 720 }, { 1024, 768 }, { 1152, 864 }, { 1280, 720 },
	{ 1280, 960 }, { 1280, 1024 }, { 1600, 900 }, { 1600, 1200 }, { 1920, 1080 }, { 1920, 1200 },
	{ 1920, 1440 }, { 2048, 1536 },
};

struct Monitor_t {
	FVidDev_t Dev;
	HMONITOR hMonitor;
	std::vector<FVidMode_t> Modes;		// Windows first, then from small to large
};

std::vector<Monitor_t> _Monitors;
bool _bEnumerated;
FVidRenderer_t _nRenderer;


FVidMode_t _MakeMode( const Size_t &Size, u8 nFlags ) {
	FVidMode_t Mode = {};
	Mode.nFlags = nFlags;
	Mode.nColorBits = _COLOR_BITS;
	Mode.nDepthBits = _DEPTH_BITS;
	Mode.nStencilBits = _STENCIL_BITS;
	Mode.nPixelsAcross = (u16)Size.nWidth;
	Mode.nPixelsDown = (u16)Size.nHeight;
	return Mode;
}

std::vector<FVidMode_t> _GetModes( const char *pszDisplay, const Size_t &Desktop ) {
	std::vector<FVidMode_t> Modes;
	for( const Size_t &Size : _WINDOW_SIZES ) {
		if( Size.nWidth < Desktop.nWidth && Size.nHeight < Desktop.nHeight ) {
			Modes.push_back( _MakeMode( Size, FVID_MODEFLAG_WINDOWED ) );
		}
	}

	// Windows lists a size once for each refresh rate.
	std::vector<Size_t> Sizes;
	DEVMODEA Setting = {};
	Setting.dmSize = sizeof( Setting );
	for( DWORD i = 0; EnumDisplaySettingsA( pszDisplay, i, &Setting ); ++i ) {
		const Size_t Size = { Setting.dmPelsWidth, Setting.dmPelsHeight };
		if( Setting.dmBitsPerPel == _COLOR_BITS && std::find( Sizes.begin(), Sizes.end(), Size ) == Sizes.end() ) {
			Sizes.push_back( Size );
		}
	}
	std::sort( Sizes.begin(), Sizes.end(), []( const Size_t &A, const Size_t &B ) {
		return std::tie( A.nWidth, A.nHeight ) < std::tie( B.nWidth, B.nHeight );
	} );
	for( const Size_t &Size : Sizes ) {
		Modes.push_back( _MakeMode( Size, FVID_MODEFLAG_NONE ) );
	}
	return Modes;
}

BOOL CALLBACK _AddMonitor( HMONITOR hMonitor, HDC, LPRECT, LPARAM ) {
	MONITORINFOEXA Info = {};
	Info.cbSize = sizeof( Info );
	DEVMODEA Desktop = {};
	Desktop.dmSize = sizeof( Desktop );
	if( !GetMonitorInfoA( hMonitor, &Info ) || !EnumDisplaySettingsA( Info.szDevice, ENUM_CURRENT_SETTINGS, &Desktop ) ) {
		return TRUE;
	}

	Monitor_t Monitor = {};
	Monitor.hMonitor = hMonitor;
	Monitor.Dev.nFlags = FVID_DEVFLAG_HW_TNL;

	DISPLAY_DEVICEA Display = {};
	Display.cb = sizeof( Display );
	for( DWORD i = 0; EnumDisplayDevicesA( nullptr, i, &Display, 0 ); ++i ) {
		if( !std::strcmp( Display.DeviceName, Info.szDevice ) ) {
			strncpy( Monitor.Dev.szName, Display.DeviceString, FVID_DEVNAME_LEN );
			break;
		}
	}
	for( size_t i = std::strlen( Monitor.Dev.szName ); i > 0 && Monitor.Dev.szName[i - 1] == ' '; --i ) {
		Monitor.Dev.szName[i - 1] = 0;
	}

	Monitor.Modes = _GetModes( Info.szDevice, { Desktop.dmPelsWidth, Desktop.dmPelsHeight } );
	if( Monitor.Modes.empty() ) {
		return TRUE;
	}

	// The main monitor is always the first.
	_Monitors.insert( ( Info.dwFlags & MONITORINFOF_PRIMARY ) ? _Monitors.begin() : _Monitors.end(), std::move( Monitor ) );
	return TRUE;
}

const Monitor_t *_GetMonitor( u32 nIndex ) {
	return ( nIndex < _Monitors.size() ) ? &_Monitors[nIndex] : nullptr;
}

}	// namespace


void fvid_Enumerate( FVidRenderer_t nRenderer ) {
	if( _bEnumerated && _nRenderer == nRenderer ) {
		return;
	}
	fvid_EnumerateReset();
	_nRenderer = nRenderer;
	_bEnumerated = true;

	// There has been no software renderer since Direct3D 8. The emulation one is Direct3D's
	// reference device, and draws on the same monitors.
	if( nRenderer == FVID_RENDERER_SOFTWARE ) {
		return;
	}

	EnumDisplayMonitors( nullptr, nullptr, _AddMonitor, 0 );
	for( size_t i = 0; i < _Monitors.size(); ++i ) {
		FVidDev_t &Dev = _Monitors[i].Dev;
		Dev.nRenderer = (u8)nRenderer;
		Dev.nOrdinal = (u8)std::count_if( _Monitors.begin(), _Monitors.begin() + i, [&Dev]( const Monitor_t &Other ) {
			return !std::strcmp( Other.Dev.szName, Dev.szName );
		} );
	}
}

void fvid_EnumerateReset( void ) {
	_Monitors = {};
	_bEnumerated = false;
}

BOOL fvid_HasEnumerated( FVidRenderer_t *pnRenderer ) {
	if( pnRenderer ) {
		*pnRenderer = _nRenderer;
	}
	return _bEnumerated;
}

u32 fvid_GetDeviceCount( void ) {
	return (u32)_Monitors.size();
}

const FVidDev_t *fvid_GetDeviceInfo( u32 nDevIndex ) {
	const Monitor_t *pMonitor = _GetMonitor( nDevIndex );
	return pMonitor ? &pMonitor->Dev : nullptr;
}

u32 fvid_GetModeCount( u32 nDevIndex ) {
	const Monitor_t *pMonitor = _GetMonitor( nDevIndex );
	return pMonitor ? (u32)pMonitor->Modes.size() : 0;
}

const FVidMode_t *fvid_GetModeInfo( u32 nDevIndex, u32 nModeIndex ) {
	return ( nModeIndex < fvid_GetModeCount( nDevIndex ) ) ? &_Monitors[nDevIndex].Modes[nModeIndex] : nullptr;
}


BOOL fvidmode_Choose( const FVidWin_t *pWinInfo, FVidModeChoice_t *pChoice ) {
	// The launcher may have made the list a while ago, and monitors come and go.
	fvid_EnumerateReset();
	fvid_Enumerate( ( pWinInfo->VidDev.nRenderer == FVID_RENDERER_EMULATION ) ? FVID_RENDERER_EMULATION : FVID_RENDERER_HARDWARE );
	if( _Monitors.empty() ) {
		DEVPRINTF( "[ FVIDMODE ] Error: Windows has no monitor.\n" );
		return FALSE;
	}

	const FVidDev_t &Dev = pWinInfo->VidDev;
	auto pMonitor = std::find_if( _Monitors.begin(), _Monitors.end(), [&Dev]( const Monitor_t &Monitor ) {
		return Monitor.Dev.nOrdinal == Dev.nOrdinal && !std::strcmp( Monitor.Dev.szName, Dev.szName );
	} );
	if( pMonitor == _Monitors.end() ) {
		pMonitor = _Monitors.begin();
		DEVPRINTF( "[ FVIDMODE ] '%s' number %u isn't there. Using '%s'.\n", Dev.szName, Dev.nOrdinal, pMonitor->Dev.szName );
	}

	const FVidMode_t &Mode = pWinInfo->VidMode;
	auto pMode = std::find_if( pMonitor->Modes.begin(), pMonitor->Modes.end(), [&Mode]( const FVidMode_t &Other ) {
		return Other.nFlags == Mode.nFlags && Other.nPixelsAcross == Mode.nPixelsAcross && Other.nPixelsDown == Mode.nPixelsDown;
	} );
	if( pMode == pMonitor->Modes.end() ) {
		pMode = pMonitor->Modes.begin();
		DEVPRINTF( "[ FVIDMODE ] The monitor has no mode of %ux%u. Using %ux%u.\n", Mode.nPixelsAcross, Mode.nPixelsDown,
				   pMode->nPixelsAcross, pMode->nPixelsDown );
	}

	pChoice->Dev = pMonitor->Dev;
	pChoice->Mode = *pMode;
	pChoice->hMonitor = pMonitor->hMonitor;
	return TRUE;
}
