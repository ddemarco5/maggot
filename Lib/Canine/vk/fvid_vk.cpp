//////////////////////////////////////////////////////////////////////////////////////
// fvid_vk.cpp - Canine's video module (fvid.h), for the Vulkan renderer.
//
// It has the window and the frames, but there is no Vulkan in it yet. The window stays
// empty, and screenshots are black.
//
// TODO: The device and the swap chain (step 5d, part 2, in docs/PORT_PLAN.md).
//////////////////////////////////////////////////////////////////////////////////////

#include "fvid.h"

#include <cstring>

#include "fcolor.h"
#include "floop.h"
#include "fmesh.h"
#include "fperf.h"
#include "frenderer.h"
#include "fres.h"
#include "ftext.h"
#include "fvidmode.h"
#include "fvk.h"
#include "fwindow.h"


BOOL FVid_bOnline;
FVidDev_t FVid_Dev;
FVidMode_t FVid_Mode;
FVidWin_t FVid_Win;
u32 FVid_nFrameCounter;
u32 FVid_nRenderFrameCounter;
u32 FVid_nSwapCounter;


namespace {

// Each pixel of a screenshot is 4 bytes: blue, green, red, alpha.
constexpr u32 _SCREENSHOT_PIXEL_BYTES = 4;

bool _bInFrame;					// Between fvid_Begin and fvid_End
bool _bFrameDrawn;				// fvid_End was called, and fvid_Swap not yet
FVidDrawOverlayFcn_t *_pDrawOverlay;
FResFrame_t _WindowResFrame;	// All that is released together with the window


// The picture is as large as it can be in the window without changing its shape.
void _PlacePicture( void ) {
	u32 nWindowWidth, nWindowHeight;
	fwindow_GetSize( &nWindowWidth, &nWindowHeight );

	const u32 nWidth = FVid_Mode.nPixelsAcross;
	const u32 nHeight = FVid_Mode.nPixelsDown;
	const f32 fScale = FMATH_MIN( (f32)nWindowWidth / (f32)nWidth, (f32)nWindowHeight / (f32)nHeight );

	FWindowPicture_t Picture = {};
	Picture.nBackWidth = nWindowWidth;
	Picture.nBackHeight = nWindowHeight;
	Picture.nWidth = FMATH_MIN( (u32)( (f32)nWidth * fScale + 0.5f ), nWindowWidth );
	Picture.nHeight = FMATH_MIN( (u32)( (f32)nHeight * fScale + 0.5f ), nWindowHeight );
	Picture.nLeft = (s32)( nWindowWidth - Picture.nWidth ) / 2;
	Picture.nTop = (s32)( nWindowHeight - Picture.nHeight ) / 2;
	Picture.nRenderWidth = nWidth;
	Picture.nRenderHeight = nHeight;
	fwindow_SetPicture( &Picture );
}


bool _MakeWindow( void *hMonitor ) {
	FWindowDesc_t Desc = {};

	// Full screen is a window that covers the monitor too. Vulkan doesn't need to take over the
	// monitor, as Direct3D 9 does.
	const bool bWindowed = ( FVid_Mode.nFlags & FVID_MODEFLAG_WINDOWED ) && !Fang_ConfigDefs.bVid_BorderlessWindow;
	Desc.nKind = bWindowed ? FWINDOW_KIND_WINDOWED : FWINDOW_KIND_BORDERLESS;
	Desc.nWidth = FVid_Mode.nPixelsAcross;
	Desc.nHeight = FVid_Mode.nPixelsDown;
	Desc.pszTitle = FVid_Win.szWindowTitle;
	Desc.hMonitor = hMonitor;
	Desc.hInstance = FVid_Win.hInstance;
	Desc.nIconID = FVid_Win.nIconIDI;
	return fwindow_Create( &Desc ) != FALSE;
}


// The modules that need to know about the window, in the order they start.
bool _TellWindowCreated( void ) {
	if( !ftex_vk_WindowCreated() ) {
		return false;
	}
	if( !fviewport_vk_WindowCreated() ) {
		ftex_vk_WindowDestroyed();
		return false;
	}
	fmesh_vk_WindowCreated();
	return true;
}

void _TellWindowDestroyed( void ) {
	fviewport_vk_WindowDestroyed();
	ftex_vk_WindowDestroyed();
}


void _CloseWindow( void ) {
	FVid_bOnline = FALSE;
	fwindow_Destroy();
	FVid_Dev = {};
	FVid_Mode = {};
	FVid_Win = {};
	FVid_nFrameCounter = 0;
	_bInFrame = false;
	_bFrameDrawn = false;
}

}	// namespace


void fvk_LogNotDrawn( cchar *pszFunction ) {
	DEVPRINTF( "fvk: not drawn yet: %s\n", pszFunction );
}


BOOL fvid_ModuleStartup( void ) {
	FVid_bOnline = FALSE;
	FVid_nSwapCounter = 0;
	_pDrawOverlay = nullptr;
	return TRUE;
}


void fvid_ModuleShutdown( void ) {
	FASSERT( !FVid_bOnline );
	fvid_EnumerateReset();
}


BOOL fvid_CreateWindow( const FVidWin_t *pWinInfo ) {
	fvid_DestroyWindow();
	_pDrawOverlay = nullptr;

	FVidModeChoice_t Choice;
	if( !fvidmode_Choose( pWinInfo, &Choice ) ) {
		return FALSE;
	}
	FVid_Win = *pWinInfo;
	FVid_Dev = Choice.Dev;
	FVid_Mode = Choice.Mode;
	FVid_Win.VidMode = Choice.Mode;

	// TODO: MSAA and the render scale (step 5o), and vsync with the swap chain.
	FVid_Win.fUnitFSAA = 0.0f;

	if( !_MakeWindow( Choice.hMonitor ) ) {
		_CloseWindow();
		return FALSE;
	}
	_PlacePicture();

	FVid_bOnline = TRUE;
	FVid_nFrameCounter = 1;
	FVid_nRenderFrameCounter = 1;
	DEVPRINTF( "fvid: the Vulkan renderer, which draws nothing yet, at %ux%u.\n", FVid_Mode.nPixelsAcross, FVid_Mode.nPixelsDown );

	_WindowResFrame = fres_GetFrame();
	if( !_TellWindowCreated() ) {
		fres_ReleaseFrame( _WindowResFrame );
		_CloseWindow();
		return FALSE;
	}
	return TRUE;
}


void fvid_DestroyWindow( void ) {
	if( !FVid_bOnline ) {
		return;
	}
	fres_ReleaseFrame( _WindowResFrame );
	_TellWindowDestroyed();
	_CloseWindow();
}


BOOL fvid_HasUserClosedWindow( void ) {
	return FVid_bOnline && fwindow_WasClosed();
}


void fvid_SetDrawOverlayFcn( FVidDrawOverlayFcn_t *pFcnDrawOverlay ) {
	_pDrawOverlay = pFcnDrawOverlay;
}


BOOL fvid_Begin( void ) {
	FASSERT( FVid_bOnline );
	FASSERT( !_bInFrame );

	_bInFrame = true;
	fcolor_GenerateMotifs();

	// With a fixed tick, this counts ticks and not frames, and floop_BeginTick does it.
	if( !floop_IsFixedTickEnabled() ) {
		fvid_IncrementFrameCounter();
	}
	++FVid_nRenderFrameCounter;
	fmesh_ResetLightList();

	return !fwindow_IsMinimized();
}


void fvid_End( void ) {
	FASSERT( FVid_bOnline );
	if( !_bInFrame ) {
		return;
	}

	// These are drawn over everything else.
	fperf_RenderPerf();
	ftext_Draw();
	if( _pDrawOverlay ) {
		_pDrawOverlay();
	}

	_bInFrame = false;
	_bFrameDrawn = true;
}


BOOL fvid_Swap( void ) {
	FASSERT( FVid_bOnline );
	FASSERT( !_bInFrame );

	frenderer_PopAll();
	if( !_bFrameDrawn ) {
		DEVPRINTF( "fvid: fvid_Swap was called without a frame.\n" );
		return TRUE;
	}
	_bFrameDrawn = false;
	++FVid_nSwapCounter;
	return TRUE;
}


void fvid_IncrementFrameCounter( void ) {
	++FVid_nFrameCounter;
}


u32 fvid_GetScreenGrabBufferSizeInBytes( void ) {
	FASSERT( FVid_bOnline );
	return (u32)FVid_Mode.nPixelsAcross * FVid_Mode.nPixelsDown * _SCREENSHOT_PIXEL_BYTES;
}


BOOL fvid_ScreenGrab( void *pDestBuffer, u32 nBufferBytes ) {
	const u32 nBytes = fvid_GetScreenGrabBufferSizeInBytes();
	if( nBufferBytes < nBytes ) {
		DEVPRINTF( "fvid: a screenshot needs %u bytes, and there are only %u.\n", nBytes, nBufferBytes );
		return FALSE;
	}
	std::memset( pDestBuffer, 0, nBytes );
	return TRUE;
}
