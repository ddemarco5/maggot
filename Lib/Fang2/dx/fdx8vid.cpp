//////////////////////////////////////////////////////////////////////////////////////
// fdx8vid.cpp - Fang video system module (DX8 version).
//
// Author: Steve Ranck     
//////////////////////////////////////////////////////////////////////////////////////
// THIS CODE IS PROPRIETARY PROPERTY OF SWINGIN' APE STUDIOS, INC.
// Copyright (c) 2000
//
// The contents of this file may not be disclosed to third
// parties, copied or duplicated in any form, in whole or in part,
// without the prior written permission of Swingin' Ape Studios, Inc.
//////////////////////////////////////////////////////////////////////////////////////
// Modification History:
//
// Date     Who         Description
// -------- ----------  --------------------------------------------------------------
// 09/18/00 Ranck       Created.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"

#include "fdx8.h"
#include "fdx8vid.h"
#include "fdx8tex.h"
#include "fdx8draw.h"
#include "ftext.h"
#include "frenderer.h"
#include "fcolor.h"
#include "fmovie2.h"
#include "fmesh.h"
#include "fclib.h"

#include "floop.h"
#include "fres.h"
#include "fperf.h"
#include "fsysinfo.h"
#include "fvidmode.h"	// PC port: the list of modes was in here
#include "fwindow.h"	// PC port: and so were the window, its focus and the mouse cursor

#include "sas_user.h"

#if FANG_PLATFORM_XB
	#include "D3d8perf.h"
#endif


//////////////////////////////////////////////////////////////////////////////////////
// Global Variables:
//////////////////////////////////////////////////////////////////////////////////////

BOOL FVid_bOnline;				// TRUE: Video system is online
f32  FVid_fBrightness;
BOOL FVid_bBegin;				// TRUE: Inside a fvid_Begin()/fvid_End() pair
u32  FVid_nFrameCounter;		// Increments each time fvid_Begin() is called
u32  FVid_nRenderFrameCounter;	// PC port: rendered frames (see fvid.h)
u32  FVid_nSwapCounter;
BOOL FVid_bPrintHiFreqErrMsg;	// Set to TRUE for one frame every few seconds. Can be used to limit the number of error messages printed.
BOOL fdx8vid_bResetting;		// TRUE: The device is being reset: only ->Release() can be used

// These are valid only when FVid_bOnline is TRUE:
FVidDev_t  FVid_Dev;			// Current device
FVidMode_t FVid_Mode;			// Current video mode
FVidWin_t  FVid_Win;			// Current window info

D3DMULTISAMPLE_TYPE FDX8Vid_nBackBufferMultisampleType;
BOOL FDX8Vid_bDestAlpha;				// PC port: the colour buffer has an alpha channel (level fog needs it - fdx8sh.cpp fsh_Fog_Enable)


//////////////////////////////////////////////////////////////////////////////////////
// Local Defines:
//////////////////////////////////////////////////////////////////////////////////////

#define _MAX_WINDOW_CREATION_CALLBACK_FCNS		20

#define _OVERRIDE_SWAP_INTERVAL					(FALSE & (SAS_ACTIVE_USER == SAS_USER_JOHN) & FANG_ENABLE_DEV_FEATURES)


//////////////////////////////////////////////////////////////////////////////////////
// Local Structures:
//////////////////////////////////////////////////////////////////////////////////////

struct _VidModeInfo_t
{
	FVidMode_t VidMode;
	D3DDISPLAYMODE DisplayMode;
	D3DFORMAT nDepthFormat;
};

struct _AdapterInfo_t
{
	FVidDev_t VidDev;
	u32 nD3DAdapterIndex;
};


//////////////////////////////////////////////////////////////////////////////////////
// Static variables:
//////////////////////////////////////////////////////////////////////////////////////

static BOOL _bModuleInitialized;
static FResFrame_t _MasterResFrame;
static BOOL _bBeginEndCalled;

static volatile BOOL _bBufferSwapReady[2];
static volatile BOOL _bBufferVSyncHit[2];
static u32 _nXBSwapCallbackHit;
static u32 _nXBPresentCalls;

static FVidDrawOverlayFcn_t *_pFcnDrawOverlay;

static int _nWindowCallbackCount;
static FDX8VidWindowCallback_t **_ppFcnWindowCallbackTable;

// Current video mode:
static D3DDEVTYPE _D3DDevType;
static HMONITOR _hMonitor;	// PC port
static _AdapterInfo_t _CurAdapterInfo;
static _VidModeInfo_t _CurVidModeInfo;

static D3DCAPS8 _DeviceCaps;

static DWORD _nBehaviorFlags;
static DWORD _nRefreshRate;
static DWORD _nPresentationInterval;

// PC port: when the engine's render size differs from the back buffer - 2x
// supersampling, a windowed mode larger than the desktop allows, or a
// borderless window over a monitor of another resolution - the scene is drawn
// into an offscreen colour/depth pair (FDX8_pSurfBack/FDX8_pSurfDepthStencil
// point at it) and scaled into the real back buffer just before Present.
static u32 _nRenderWidth, _nRenderHeight;
static BOOL _bOffscreenWanted;
static IDirect3DSurface8 *_pRealBackBuffer, *_pRealDepthStencil;	// non-NULL while rendering offscreen
static RECT _OffscreenDestRect;
static BOOL _bOffscreenLetterbox;
static D3DTEXTUREFILTERTYPE _nOffscreenFilter;
static D3DMULTISAMPLE_TYPE _nOffscreenMultisampleType;	// PC port: the AA the player asked for, moved onto the offscreen target
static IDirect3DSurface8 *_pOffscreenResolve;			// its resolve surface, when it is multisampled
static D3DPRESENT_PARAMETERS _PresentationParms;

static D3DGAMMARAMP _GammaRamp;

// Window operation:
static volatile BOOL _bDeviceLost;


//////////////////////////////////////////////////////////////////////////////////////
// Static Functions:
//////////////////////////////////////////////////////////////////////////////////////

static void _ClearData( void );
static void _ClearVideoData( void );
static BOOL _CheckDepthStencilFormat( UINT nD3DAdapterIndex, D3DDEVTYPE DevType, D3DFORMAT nColorFormat, D3DFORMAT nDepthStencilFormat );
static D3DMULTISAMPLE_TYPE _GetMultiSampleType( const _AdapterInfo_t *pAdapterInfo, const _VidModeInfo_t *pVidModeInfo, f32 *pfUnitFSAA );
static DWORD _ComputePresentationInterval( u32 *pnSwapInterval, const D3DCAPS8 *pCaps );
static BOOL _SwapBuffers( void );
static void _AcquireOffscreenSurfaces( void );
static void _ReleaseOffscreenSurfaces( void );
static D3DFORMAT _ChooseDepthFormat( u8 *pnDepthBits, u8 *pnStencilBits );
static void _TellWindowPicture( void );
static void _ApplyGammaRamp( f32 fUnitGamma );
static BOOL _CreateWindow( void );
static void _DestroyWindow( void );
static s32  _FindWindowCallbackFunction( FDX8VidWindowCallback_t *pFcnWindowCallback );
static BOOL _CallWindowCallbackFunctions( FDX8VidEvent_e nEvent );


#if FANG_PLATFORM_WIN
	static LRESULT CALLBACK _UnSubclassD3DsWndProc( HWND hWnd, UINT nMsg, WPARAM wParam, LPARAM lParam );
	static WNDPROC _D3DSubclassedWndProc=NULL;
#endif


//////////////////////////////////////////////////////////////////////////////////////
// Implementation:
//////////////////////////////////////////////////////////////////////////////////////

//
//
//
BOOL fvid_ModuleStartup( void ) 
{
	FASSERT( !_bModuleInitialized );

	_ClearData();

	FVid_fBrightness = 1.f;

	_nWindowCallbackCount = 0;
	_ppFcnWindowCallbackTable = (FDX8VidWindowCallback_t **)fres_Alloc( sizeof(FDX8VidWindowCallback_t *) * _MAX_WINDOW_CREATION_CALLBACK_FCNS );
	if( _ppFcnWindowCallbackTable == NULL ) {
		return FALSE;
	}

	// Uncomment this if you want instantaneous GPU errors
//	D3D__SingleStepPusher = TRUE;

	fdx8vid_bResetting = FALSE;
	_bModuleInitialized = TRUE;
	_pFcnDrawOverlay = NULL;

	FVid_nSwapCounter = 0;

	return TRUE;
}


//
//
//
void fvid_ModuleShutdown( void ) 
{
	FASSERT( _bModuleInitialized );
	FASSERT( !FVid_bOnline );
	FASSERT( _nWindowCallbackCount == 0 );	// Someone didn't unregister their window callback function!

	fvid_EnumerateReset();

	_ClearData();

	_bModuleInitialized = FALSE;
}


//
//
//
FVidDrawOverlayFcn_t *fvid_GetDrawOverlayFcn( void ) 
{
	FASSERT( _bModuleInitialized );
	return _pFcnDrawOverlay;
}


//
//
//
void fvid_SetDrawOverlayFcn( FVidDrawOverlayFcn_t *pFcnDrawOverlay ) 
{
	FASSERT( _bModuleInitialized );
	_pFcnDrawOverlay = pFcnDrawOverlay;
}


//
//
//
BOOL fvid_CreateWindow( const FVidWin_t *pWinInfo ) 
{
	FVidModeChoice_t Choice;	// PC port
	u32 i;

	FASSERT( _bModuleInitialized );

	FASSERT( pWinInfo->VidDev.nRenderer>=0 && pWinInfo->VidDev.nRenderer<FVID_RENDERER_COUNT );
	FASSERT( pWinInfo->nSwapInterval==0 || pWinInfo->nSwapInterval==1 || pWinInfo->nSwapInterval==2 );
	FASSERT_UNIT_FLOAT( pWinInfo->fUnitFSAA );

	fvid_DestroyWindow();
	_pFcnDrawOverlay = NULL;

	// PC port: the list of monitors and modes isn't Direct3D's any more (fvidmode.h)
	if( !fvidmode_Choose( pWinInfo, &Choice ) )
	{
		return FALSE;
	}

	FDX8_pD3D = Direct3DCreate8( D3D_SDK_VERSION );
	if( !FDX8_pD3D )
	{
		DEVPRINTF( "fvid: Direct3D 9 isn't available.\n" );
		return FALSE;
	}

	// Direct3D has its own number for the monitor...
	_CurAdapterInfo.VidDev = Choice.Dev;
	_CurAdapterInfo.nD3DAdapterIndex = D3DADAPTER_DEFAULT;
	for( i=0; i<FDX8_pD3D->GetAdapterCount(); i++ )
	{
		if( FDX8_pD3D->GetAdapterMonitor( i ) == (HMONITOR)Choice.hMonitor )
		{
			_CurAdapterInfo.nD3DAdapterIndex = i;
			break;
		}
	}
	_hMonitor = FDX8_pD3D->GetAdapterMonitor( _CurAdapterInfo.nD3DAdapterIndex );

	_D3DDevType = ( Choice.Dev.nRenderer == FVID_RENDERER_EMULATION ) ? D3DDEVTYPE_REF : D3DDEVTYPE_HAL;
	_CurVidModeInfo.VidMode = Choice.Mode;

	FVid_Win = *pWinInfo;
	FVid_Dev = Choice.Dev;
	FVid_Mode = Choice.Mode;

	if( _CreateWindow() ) 
	{
		fdx8_InitD3DState();
		if( _CallWindowCallbackFunctions( FDX8VID_EVENT_WINDOW_CREATED ) ) 
		{
			return TRUE;
		}

		_DestroyWindow();

		return FALSE;
	} 
	else 
	{
		FDX8_SAFE_RELEASE( FDX8_pD3D );
		return FALSE;
	}
}


//
//
//
void fvid_DestroyWindow( void ) 
{
	FASSERT( _bModuleInitialized );

	if( FVid_bOnline ) 
	{
		_CallWindowCallbackFunctions( FDX8VID_EVENT_WINDOW_DESTROYED );

		if( FVid_bBegin ) 
		{
			fvid_End();
		}

		_DestroyWindow();
	}
}


//
//
//
BOOL fvid_IsMinimized( void ) 
{
	FASSERT( _bModuleInitialized );

	if( FVid_bOnline ) 
	{
		return fwindow_IsMinimized();
	} 
	else 
	{
		return FALSE;
	}
}


//
//
//
BOOL fvid_HasUserClosedWindow( void ) 
{
	FASSERT( _bModuleInitialized );

	if( FVid_bOnline ) 
	{
		return fwindow_WasClosed();
	}

	return FALSE;
}


//
//
//
BOOL fvid_Begin( void ) 
{
	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );
	FASSERT( !FVid_bBegin );

	FVid_bBegin = TRUE;

	fcolor_GenerateMotifs();
	// PC port: with a fixed tick the frame counter counts simulated ticks
	// (floop_BeginTick) - the game and engine use it as "the current game frame"
	// (AI alternate-frame work, verlet and liquid once-per-frame guards, damage
	// and collision stamps), which on the Xbox was one draw per tick.
	if( !floop_IsFixedTickEnabled() ) {
		fvid_IncrementFrameCounter();
	}
	FVid_nRenderFrameCounter++;	// PC port: this frame is being drawn
	fmesh_ResetLightList();

	FDX8_pDev->BeginScene();

	// If the graphics window is minimized or if the device is lost,
	// there's no need to have the game render anything...
	return !(fwindow_IsMinimized() || _bDeviceLost);
}


//
//
//
void fvid_End( void ) 
{
	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );

	if( FVid_bBegin ) 
	{
		_bBeginEndCalled = TRUE;

		fperf_RenderPerf();

		#if !FANG_PRODUCTION_BUILD && !FANG_DEBUG_BUILD
			if ( FPerf_nDisplayPerfType != FPERF_TYPE_NONE )
			{
				MEMORYSTATUS stat;
				GlobalMemoryStatus( &stat );
				if ( ((u32)FLoop_nTotalLoopSecs % 15) < 2 )
				{
					if ( FRes_CFHeap.GetFreeBytes() <= 0 || ((s32)stat.dwAvailPhys - (s32)(64 * 1024 * 1024)) <= 0 )
					{
						ftext_DebugPrintf( 0.5f, 0.3f, "~s1.50~c99111199~w1~acCURRENTLY EXCEEDING MEMORY!!!" );
					}
				}
			}
		#endif

//	to spew the heap status and allocations to the stdo
//		if (FVid_nSwapCounter == 250)
//		{
//			fheap_ShowMemoryTracking();
//		}
//
		ftext_Draw();

		if( _pFcnDrawOverlay ) {
			_pFcnDrawOverlay();
		}

		FVid_bBegin = FALSE;

		FDX8_pDev->EndScene();
	}
}


//
//
//
BOOL fvid_Swap( void ) 
{
	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );
	FASSERT( !FVid_bBegin );

//	_fsound_Update();

	frenderer_PopAll();

	if( _bBeginEndCalled ) 
	{
		_bBeginEndCalled = FALSE;
		return _SwapBuffers();
	} 
	else 
	{
		DEVPRINTF( "fvid_Swap(): Begin/End vid functions have not been called. Cannot render.\n" );
		_bBeginEndCalled = FALSE;
		return TRUE;
	}
}


//
//
//
void fvid_Flush( void ) 
{
	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );
	FASSERT( !FVid_bBegin );

	// No implementation necessary for DX8.
}


//
//
//
void fvid_ResetFrameCounter( void ) 
{
	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );

	FVid_nFrameCounter = 1;
	FVid_nRenderFrameCounter = 1;	// PC port
	FVid_bPrintHiFreqErrMsg = FALSE;
}


//
//
//
void fvid_IncrementFrameCounter( void ) 
{
	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );

	FVid_nFrameCounter++;

	FVid_bPrintHiFreqErrMsg = FALSE;
	if( !(FVid_nFrameCounter & 63) ) 
	{
		FVid_bPrintHiFreqErrMsg = TRUE;
	} 
}


//
// Returns the size of the screen-grab buffer, in bytes.
//
u32 fvid_GetScreenGrabBufferSizeInBytes( void ) 
{
	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );

	return (FVid_Mode.nPixelsAcross * FVid_Mode.nPixelsDown * sizeof(u32) );
}


//
// Stores the contects of the front buffer into the pDestBuffer.
// Each pixel will be converted to A8R8G8B8 format (char[0]=blue, char[1]=green, char[2]=red, char[3]=alpha)
//
BOOL fvid_ScreenGrab( void *pDestBuffer, u32 nBufferBytes ) 
{
#if FANG_PLATFORM_XB
	// TODO
	return FALSE;
#else
	IDirect3DSurface8 *pSurface;
	D3DLOCKED_RECT LockedRect;
	u32 nScreenGrabBytes;

	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );

	nScreenGrabBytes = FVid_Mode.nPixelsAcross * FVid_Mode.nPixelsDown * sizeof(u32);

	if( nBufferBytes < nScreenGrabBytes ) 
	{
		DEVPRINTF( "fvid_ScreenGrab(): Insufficient buffer size specified: %u (%u needed)\n", nBufferBytes, nScreenGrabBytes );
		return FALSE;
	}

	// PC port: copy the back buffer rather than the front buffer. The front
	// buffer is the whole desktop when the game runs in a window, which is why
	// windowed screenshots used to be refused outright; the back buffer is our
	// own frame in either mode. FDX8_pSurfBack rather than GetBackBuffer(): when
	// rendering offscreen the frame is there, at full render resolution.
	IDirect3DSurface8 *pBackBuffer = FDX8_pSurfBack;
	pBackBuffer->AddRef();

	D3DSURFACE_DESC BackBufferDesc;
	pBackBuffer->GetDesc( &BackBufferDesc );

	// PC port: a multisampled back buffer can't be read back directly; resolve
	// it into a plain render target first.
	if( BackBufferDesc.MultiSampleType != D3DMULTISAMPLE_NONE )
	{
		IDirect3DSurface8 *pResolved = NULL;

		if( FAILED( FDX8_pDev->CreateRenderTarget( BackBufferDesc.Width, BackBufferDesc.Height, BackBufferDesc.Format, D3DMULTISAMPLE_NONE, FALSE, &pResolved ) ) ||
			FAILED( FDX8_pDev->StretchRect( pBackBuffer, NULL, pResolved, NULL, D3DTEXF_NONE ) ) )
		{
			if( pResolved )
			{
				pResolved->Release();
			}
			pBackBuffer->Release();
			DEVPRINTF( "fvid_ScreenGrab(): Could not resolve the multisampled back buffer.\n" );
			return FALSE;
		}

		pBackBuffer->Release();
		pBackBuffer = pResolved;
		pBackBuffer->GetDesc( &BackBufferDesc );
	}

	if( FAILED( FDX8_pDev->CreateImageSurface( BackBufferDesc.Width, BackBufferDesc.Height, BackBufferDesc.Format, &pSurface ) ) )
	{
		pBackBuffer->Release();
		DEVPRINTF( "fvid_ScreenGrab(): Could not create temporary D3D surface.\n" );
		return FALSE;
	}

	if( FAILED( FDX8_pDev->GetRenderTargetData( pBackBuffer, pSurface ) ) )
	{
		pSurface->Release();
		pBackBuffer->Release();
		DEVPRINTF( "fvid_ScreenGrab(): Could not grab screen.\n" );
		return FALSE;
	}

	pBackBuffer->Release();

	pSurface->LockRect( &LockedRect, NULL, D3DLOCK_READONLY );

	{
		// The locked pitch is not always width*4, so copy a row at a time.
		const u8 *pSrcRow = (const u8 *)LockedRect.pBits;
		u8 *pDestRow = (u8 *)pDestBuffer;
		u32 nRowBytes = FMATH_MIN( BackBufferDesc.Width, FVid_Mode.nPixelsAcross ) * sizeof(u32);
		u32 nRowCount = FMATH_MIN( BackBufferDesc.Height, FVid_Mode.nPixelsDown );
		u32 nRow;

		for( nRow = 0; nRow < nRowCount; nRow++ )
		{
			fang_MemCopy( pDestRow, pSrcRow, nRowBytes );
			pSrcRow += LockedRect.Pitch;
			pDestRow += FVid_Mode.nPixelsAcross * sizeof(u32);
		}
	}

	pSurface->UnlockRect();
	pSurface->Release();

	return TRUE;
#endif
}


//
// fUnitGamma can range from 0.0f to 1.0f (0.5f is default)
//
void fvid_SetGamma( f32 fUnitGamma )
{
	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );
	FASSERT_UNIT_FLOAT( fUnitGamma );

	_ApplyGammaRamp( fUnitGamma );
}

// PC port: the body of fvid_SetGamma, usable while the window is being created.
static void _ApplyGammaRamp( f32 fUnitGamma )
{
	int i, nNormalGamma, nGammaExtent, nGamma;
	f32 fInterp, fVal;
	D3DGAMMARAMP GammaRamp;

	if( fUnitGamma >= 0.5f ) {
		fInterp = (fUnitGamma - 0.5f) * 2.0f;
	} else {
		fInterp = 1.0f - (fUnitGamma * 2.0f);
	}

	for( i=0, nNormalGamma=0; i<256; i++, nNormalGamma+=256 ) {
		if( fUnitGamma >= 0.5f ) {
			// Calculate the max gamma...
			fVal = (f32)(256 - i);
			nGammaExtent = 65536 - (int)( fVal * fVal * fVal * 0.00390625f );
		} else {
			// Calculate the min gamma...
			fVal = (f32)i;
			nGammaExtent = (int)( fVal * fVal * fVal * 0.00390625f );
		}

		// Interpolate between normal gamma and the extent that was calculated...
		nGamma = nNormalGamma + (int)( (f32)(nGammaExtent - nNormalGamma) * fInterp );
		FMATH_CLAMP( nGamma, 0, 65535 );

		// Set the D3D ramp...
		GammaRamp.red[i] = nGamma;
		GammaRamp.green[i] = nGamma;
		GammaRamp.blue[i] = nGamma;
	}

	FDX8_pDev->SetGammaRamp( D3DSGR_NO_CALIBRATION, &GammaRamp );
}


//
//
//
void fdx8vid_RegisterWindowCallbackFunction( FDX8VidWindowCallback_t *pFcnWindowCallback ) 
{
	FASSERT( _bModuleInitialized );

	if( pFcnWindowCallback == NULL ) 
	{
		return;
	}

	FASSERT( _FindWindowCallbackFunction( pFcnWindowCallback ) == -1 );
	FASSERT( _nWindowCallbackCount < _MAX_WINDOW_CREATION_CALLBACK_FCNS );

	_ppFcnWindowCallbackTable[_nWindowCallbackCount++] = pFcnWindowCallback;
}


//
//
//
void fdx8vid_UnregisterWindowCallbackFunction( FDX8VidWindowCallback_t *pFcnWindowCallback ) 
{
	int i, nIndex;

	FASSERT( _bModuleInitialized );

	if( pFcnWindowCallback == NULL ) {
		return;
	}

	nIndex = _FindWindowCallbackFunction( pFcnWindowCallback );

	if( nIndex != -1 ) {
		// Function found...

		for( i=nIndex+1; i<_nWindowCallbackCount; i++ ) {
			_ppFcnWindowCallbackTable[i-1] = _ppFcnWindowCallbackTable[i];
		}

		_nWindowCallbackCount--;
	}
}


//
//
//
BOOL fdx8vid_IsWindowCallbackFunctionRegistered( FDX8VidWindowCallback_t *pFcnWindowCallback ) 
{
	FASSERT( _bModuleInitialized );

	if( pFcnWindowCallback == NULL ) 
	{
		return TRUE;
	}

	if( _FindWindowCallbackFunction( pFcnWindowCallback ) != -1 ) 
	{
		return TRUE;
	} 
	else 
	{
		return FALSE;
	}
}


//
//
//
BOOL fdx8vid_CheckDeviceFormat( DWORD nUsageFlags, D3DRESOURCETYPE nResourceType, D3DFORMAT nFormatToCheck ) 
{
	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );

	if( SUCCEEDED( FDX8_pD3D->CheckDeviceFormat(
						_CurAdapterInfo.nD3DAdapterIndex,
						_D3DDevType,
						_CurVidModeInfo.DisplayMode.Format,
						nUsageFlags,
						nResourceType,
						nFormatToCheck
						) ) ) 
	{
		return TRUE;
	}

	return FALSE;
}


//
//
//
BOOL fdx8vid_CheckDepthStencilMatch( D3DFORMAT nColorFormat, D3DFORMAT nDepthStencilFormat ) 
{
	HRESULT nResult;

	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );

	nResult = FDX8_pD3D->CheckDepthStencilMatch(
						_CurAdapterInfo.nD3DAdapterIndex,
						_D3DDevType,
						_CurVidModeInfo.DisplayMode.Format,
						nColorFormat,
						nDepthStencilFormat
					);

	if( nResult == D3D_OK ) 
	{
		return TRUE;
	}

	return FALSE;
}


//
//
//
BOOL fdx8vid_IsDeviceLost( void ) 
{
	FASSERT( _bModuleInitialized );
	FASSERT( FVid_bOnline );
	return _bDeviceLost;
}


//
//
//
static void _ClearData( void ) 
{
	FVid_bOnline = FALSE;

	FDX8_pD3D = NULL;
	FDX8_pDev = NULL;
	FDX8_pSurfBack = NULL;
	FDX8_pSurfDepthStencil = NULL;

	_ClearVideoData();
}


//
//
//
static void _ClearVideoData( void ) 
{
	FANG_ZEROSTRUCT( FVid_Dev );
	FANG_ZEROSTRUCT( FVid_Mode );
	FANG_ZEROSTRUCT( FVid_Win );

	_bBeginEndCalled = FALSE;

	FVid_bBegin = FALSE;
	FVid_nFrameCounter = 0;
	FVid_bPrintHiFreqErrMsg = FALSE;
}


//
//
//
static BOOL _CheckDepthStencilFormat( UINT nD3DAdapterIndex, D3DDEVTYPE DevType, D3DFORMAT nColorFormat, D3DFORMAT nDepthStencilFormat ) 
{
	// See if this depth/stencil format is supported at all by the device...
	if( FAILED( FDX8_pD3D->CheckDeviceFormat( nD3DAdapterIndex, DevType, nColorFormat, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, nDepthStencilFormat ) ) ) 
	{
		// Not supported...
		return FALSE;
	}

	// See if this depth/stencil format is compatible with our render target format...
	if( FAILED( FDX8_pD3D->CheckDepthStencilMatch( nD3DAdapterIndex, DevType, nColorFormat, nColorFormat, nDepthStencilFormat ) ) ) 
	{
		// Not supported...
		return FALSE;
	}

	// Supported...

	return TRUE;
}


// PC port: the best depth buffer there is for the display mode. Was part of the list of modes.
static D3DFORMAT _ChooseDepthFormat( u8 *pnDepthBits, u8 *pnStencilBits )
{
	static const struct { D3DFORMAT nFormat; u8 nDepthBits, nStencilBits; } __aFormats[] = {
		{ D3DFMT_D24S8, 24, 8 }, { D3DFMT_D24X8, 24, 0 }, { D3DFMT_D16, 16, 0 }
	};
	u32 i;

	for( i=0; i<sizeof(__aFormats)/sizeof(__aFormats[0]); i++ )
	{
		if( _CheckDepthStencilFormat( _CurAdapterInfo.nD3DAdapterIndex, _D3DDevType, _CurVidModeInfo.DisplayMode.Format, __aFormats[i].nFormat ) )
		{
			*pnDepthBits = __aFormats[i].nDepthBits;
			*pnStencilBits = __aFormats[i].nStencilBits;
			return __aFormats[i].nFormat;
		}
	}
	return D3DFMT_UNKNOWN;
}


//
//
//
static D3DMULTISAMPLE_TYPE _GetMultiSampleType( const _AdapterInfo_t *pAdapterInfo, const _VidModeInfo_t *pVidModeInfo, f32 *pfUnitFSAA ) 
{
	u32 i, nTableEntryCount, nTableIndex;

	static struct 
	{
		D3DMULTISAMPLE_TYPE nD3DMultiSampleType;
		BOOL8 bSupported;
		BOOL8 bTableEnd;
	} __aMultiSampleTable[] = {
#if FANG_PLATFORM_WIN
		D3DMULTISAMPLE_NONE,		FALSE,	FALSE,	// D3DMULTISAMPLE_NONE must be the first entry,
		D3DMULTISAMPLE_2_SAMPLES,	FALSE,	FALSE,	//   and these values from range from low to high...
		D3DMULTISAMPLE_3_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_4_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_5_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_6_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_7_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_8_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_9_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_10_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_11_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_12_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_13_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_14_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_15_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_16_SAMPLES,	FALSE,	FALSE,

		D3DMULTISAMPLE_NONE,		FALSE,	TRUE
#else
		D3DMULTISAMPLE_NONE,		FALSE,	FALSE,	// D3DMULTISAMPLE_NONE must be the first entry,
		D3DMULTISAMPLE_2_SAMPLES,	FALSE,	FALSE,	//   and these values from range from low to high...
		D3DMULTISAMPLE_4_SAMPLES,	FALSE,	FALSE,
		D3DMULTISAMPLE_9_SAMPLES,	FALSE,	FALSE,

		D3DMULTISAMPLE_NONE,		FALSE,	TRUE
#endif
	};

	// Count the entries in the table
	nTableEntryCount = 0;
	for( i=0; !__aMultiSampleTable[i].bTableEnd; i++ ) nTableEntryCount++;
	FASSERT( nTableEntryCount );

	__aMultiSampleTable[0].bSupported = TRUE;

	for( i=1; i<nTableEntryCount; i++ ) 
	{
		__aMultiSampleTable[i].bSupported = TRUE;

		if( FDX8_pD3D->CheckDeviceMultiSampleType(
				pAdapterInfo->nD3DAdapterIndex,
				_D3DDevType,
				pVidModeInfo->DisplayMode.Format,
				!!(pVidModeInfo->VidMode.nFlags & FVID_MODEFLAG_WINDOWED),
				__aMultiSampleTable[i].nD3DMultiSampleType
			) != D3D_OK ) 
		{
			// Multisample type is not supported in color buffer...
			__aMultiSampleTable[i].bSupported = FALSE;
			continue;
		}

		if( FDX8_pD3D->CheckDeviceMultiSampleType(
				pAdapterInfo->nD3DAdapterIndex,
				_D3DDevType,
				pVidModeInfo->nDepthFormat,
				!!(pVidModeInfo->VidMode.nFlags & FVID_MODEFLAG_WINDOWED),
				__aMultiSampleTable[i].nD3DMultiSampleType
			) != D3D_OK ) 
		{
			// Multisample type is supported in depth/stencil buffer...
			__aMultiSampleTable[i].bSupported = FALSE;
		}
	}

	nTableIndex = (u32)( *pfUnitFSAA * (float)nTableEntryCount );
	if( nTableIndex == nTableEntryCount ) 
	{
		nTableIndex--;
	}

	for( ; !__aMultiSampleTable[nTableIndex].bSupported; nTableIndex-- );

	*pfUnitFSAA = (float)nTableIndex / (float)(nTableEntryCount-1);

	return __aMultiSampleTable[nTableIndex].nD3DMultiSampleType;
}


//
//
//
static DWORD _ComputePresentationInterval( u32 *pnSwapInterval, const D3DCAPS8 *pCaps ) 
{
	FASSERT( *pnSwapInterval>=0 && *pnSwapInterval<=2 );

#if _OVERRIDE_SWAP_INTERVAL
//	return D3DPRESENT_INTERVAL_TWO;
//	return D3DPRESENT_INTERVAL_ONE;
	return D3DPRESENT_INTERVAL_ONE_OR_IMMEDIATE;
//	return D3DPRESENT_INTERVAL_IMMEDIATE;
#endif

	switch( *pnSwapInterval ) 
	{
	case 0:
		// Immedate...
		if( pCaps->PresentationIntervals & D3DPRESENT_INTERVAL_IMMEDIATE ) 
		{
			*pnSwapInterval = 0;
			return D3DPRESENT_INTERVAL_IMMEDIATE;
		}

	case 1:
		// Next vblank...
		#if FANG_PLATFORM_XB
			if( pCaps->PresentationIntervals & D3DPRESENT_INTERVAL_ONE_OR_IMMEDIATE  ) 
			{
				*pnSwapInterval = 1;
				return D3DPRESENT_INTERVAL_ONE_OR_IMMEDIATE;
			}
		#endif

		if( pCaps->PresentationIntervals & D3DPRESENT_INTERVAL_ONE ) 
		{
			*pnSwapInterval = 1;
			return D3DPRESENT_INTERVAL_ONE;
		}
		if( pCaps->PresentationIntervals & D3DPRESENT_INTERVAL_IMMEDIATE ) 
		{
			*pnSwapInterval = 0;
			return D3DPRESENT_INTERVAL_IMMEDIATE;
		}

	case 2:
		// Next vblank...
		if( pCaps->PresentationIntervals & D3DPRESENT_INTERVAL_TWO ) 
		{
			*pnSwapInterval = 2;
			return D3DPRESENT_INTERVAL_TWO;
		}
		if( pCaps->PresentationIntervals & D3DPRESENT_INTERVAL_IMMEDIATE ) 
		{
			*pnSwapInterval = 0;
			return D3DPRESENT_INTERVAL_IMMEDIATE;
		}
		if( pCaps->PresentationIntervals & D3DPRESENT_INTERVAL_THREE ) 
		{
			*pnSwapInterval = 3;
			return D3DPRESENT_INTERVAL_THREE;
		}
		if( pCaps->PresentationIntervals & D3DPRESENT_INTERVAL_FOUR ) 
		{
			*pnSwapInterval = 4;
			return D3DPRESENT_INTERVAL_FOUR;
		}
	}

	// Uhhhhhhhhhhhh.... not quite sure what to do here.
	// Guess I'll just return DEFAULT, even though it's not really
	// a valid flag. We'll just let CreateDevice handle the
	// failure...

	return D3DPRESENT_INTERVAL_DEFAULT;
}

// PC port: see _bOffscreenWanted. Called with FDX8_pSurfBack and
// FDX8_pSurfDepthStencil holding the device's own buffers; on success they are
// swapped for offscreen ones at the render size and the originals are kept
// for _SwapBuffers. On failure the engine simply renders at the back buffer
// size.
static void _AcquireOffscreenSurfaces( void )
{
	if( !_bOffscreenWanted || _pRealBackBuffer )
	{
		return;
	}

	D3DSURFACE_DESC BackDesc;
	IDirect3DSurface8 *pColor = NULL, *pDepth = NULL, *pResolve = NULL;

	FDX8_pSurfBack->GetDesc( &BackDesc );

	// The scene is drawn here, so this is where multisampling has to live.
	// D3D9 will not stretch a multisampled surface - it can only resolve it
	// 1:1 - so a plain surface of the same size takes the resolve, and that
	// is what gets scaled into the back buffer (_SwapBuffers). Screenshots
	// already resolve a multisampled FDX8_pSurfBack (fvid_ScreenGrab).
	if( _nOffscreenMultisampleType != D3DMULTISAMPLE_NONE )
	{
		if( FAILED( FDX8_pDev->CreateRenderTarget( _nRenderWidth, _nRenderHeight, BackDesc.Format, _nOffscreenMultisampleType, FALSE, &pColor ) ) ||
			FAILED( FDX8_pDev->CreateDepthStencilSurface( _nRenderWidth, _nRenderHeight, _CurVidModeInfo.nDepthFormat, _nOffscreenMultisampleType, &pDepth ) ) ||
			FAILED( FDX8_pDev->CreateRenderTarget( _nRenderWidth, _nRenderHeight, BackDesc.Format, D3DMULTISAMPLE_NONE, FALSE, &pResolve ) ) )
		{
			DEVPRINTF( "fvid: could not multisample (type %d) the %ux%u offscreen buffers - rendering them without AA.\n",
					   (int)_nOffscreenMultisampleType, _nRenderWidth, _nRenderHeight );
			FDX8_SAFE_RELEASE( pColor );
			FDX8_SAFE_RELEASE( pDepth );
			FDX8_SAFE_RELEASE( pResolve );
			_nOffscreenMultisampleType = D3DMULTISAMPLE_NONE;
		}
	}

	if( !pColor && ( FAILED( FDX8_pDev->CreateRenderTarget( _nRenderWidth, _nRenderHeight, BackDesc.Format, D3DMULTISAMPLE_NONE, FALSE, &pColor ) ) ||
		FAILED( FDX8_pDev->CreateDepthStencilSurface( _nRenderWidth, _nRenderHeight, _CurVidModeInfo.nDepthFormat, D3DMULTISAMPLE_NONE, &pDepth ) ) ) )
	{
		DEVPRINTF( "fvid: could not create %ux%u offscreen buffers - rendering at the back buffer size.\n", _nRenderWidth, _nRenderHeight );
		FDX8_SAFE_RELEASE( pColor );
		FDX8_SAFE_RELEASE( pDepth );
		_bOffscreenWanted = FALSE;
		return;
	}

	// Fit the scene into the back buffer, keeping its aspect ratio.
	f32 fScale = FMATH_MIN( (f32)BackDesc.Width / (f32)_nRenderWidth, (f32)BackDesc.Height / (f32)_nRenderHeight );
	s32 nDestWidth = (s32)( (f32)_nRenderWidth * fScale + 0.5f );
	s32 nDestHeight = (s32)( (f32)_nRenderHeight * fScale + 0.5f );
	FMATH_CLAMPMAX( nDestWidth, (s32)BackDesc.Width );
	FMATH_CLAMPMAX( nDestHeight, (s32)BackDesc.Height );
	_OffscreenDestRect.left = ( (s32)BackDesc.Width - nDestWidth ) / 2;
	_OffscreenDestRect.top = ( (s32)BackDesc.Height - nDestHeight ) / 2;
	_OffscreenDestRect.right = _OffscreenDestRect.left + nDestWidth;
	_OffscreenDestRect.bottom = _OffscreenDestRect.top + nDestHeight;
	_bOffscreenLetterbox = ( nDestWidth != (s32)BackDesc.Width || nDestHeight != (s32)BackDesc.Height );

	_nOffscreenFilter = ( FDX8_Caps.StretchRectFilterCaps & ( D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFLINEAR ) ) ? D3DTEXF_LINEAR : D3DTEXF_POINT;

	_pRealBackBuffer = FDX8_pSurfBack;
	_pRealDepthStencil = FDX8_pSurfDepthStencil;
	FDX8_pSurfBack = pColor;
	FDX8_pSurfDepthStencil = pDepth;
	_pOffscreenResolve = pResolve;
	DEVPRINTF( "fvid: offscreen buffers %ux%u, multisample type %d.\n", _nRenderWidth, _nRenderHeight, (int)_nOffscreenMultisampleType );
	fdx9_SetRenderTarget( FDX8_pDev, FDX8_pSurfBack, FDX8_pSurfDepthStencil );
}

// PC port: rebinds and releases the device's own buffers kept by
// _AcquireOffscreenSurfaces. FDX8_pSurfBack/FDX8_pSurfDepthStencil (the
// offscreen pair) are left for the caller to release.
static void _ReleaseOffscreenSurfaces( void )
{
	if( !_pRealBackBuffer )
	{
		return;
	}

	if( FDX8_pDev && !fdx8vid_bResetting )
	{
		fdx9_SetRenderTarget( FDX8_pDev, _pRealBackBuffer, _pRealDepthStencil );
	}
	FDX8_SAFE_RELEASE( _pRealBackBuffer );
	FDX8_SAFE_RELEASE( _pRealDepthStencil );
	FDX8_SAFE_RELEASE( _pOffscreenResolve );
}

// PC port: tells the window where the picture is in it, for the mouse.
static void _TellWindowPicture( void )
{
	FWindowPicture_t Picture;

	Picture.nBackWidth = _PresentationParms.BackBufferWidth;
	Picture.nBackHeight = _PresentationParms.BackBufferHeight;
	if( _pRealBackBuffer )
	{
		Picture.nLeft = _OffscreenDestRect.left;
		Picture.nTop = _OffscreenDestRect.top;
		Picture.nWidth = _OffscreenDestRect.right - _OffscreenDestRect.left;
		Picture.nHeight = _OffscreenDestRect.bottom - _OffscreenDestRect.top;
		Picture.nRenderWidth = _nRenderWidth;
		Picture.nRenderHeight = _nRenderHeight;
	}
	else
	{
		Picture.nLeft = Picture.nTop = 0;
		Picture.nWidth = Picture.nRenderWidth = Picture.nBackWidth;
		Picture.nHeight = Picture.nRenderHeight = Picture.nBackHeight;
	}
	fwindow_SetPicture( &Picture );
}

// Returns TRUE if successful, or FALSE if a catastrophic error
// occurred. If a catastrophic error is reported, the game has
// no choice but to shut down without any further graphics
// processing.
static BOOL _SwapBuffers( void )
{
#if FANG_PLATFORM_WIN
	if( _pRealBackBuffer )
	{
		// PC port: scale the offscreen scene into the back buffer - resolving
		// it first when it is multisampled, since that can only be copied 1:1.
		IDirect3DSurface8 *pScene = FDX8_pSurfBack;
		if( _pOffscreenResolve )
		{
			FDX8_pDev->StretchRect( FDX8_pSurfBack, NULL, _pOffscreenResolve, NULL, D3DTEXF_NONE );
			pScene = _pOffscreenResolve;
		}
		if( _bOffscreenLetterbox )
		{
			FDX8_pDev->ColorFill( _pRealBackBuffer, NULL, D3DCOLOR_XRGB( 0, 0, 0 ) );
		}
		FDX8_pDev->StretchRect( pScene, NULL, _pRealBackBuffer, &_OffscreenDestRect, _nOffscreenFilter );
	}

	if( FDX8_pDev->Present( NULL, NULL, NULL, NULL ) == D3DERR_DEVICELOST )
	{
		// Device lost...

		_bDeviceLost = TRUE;

		if( FDX8_pDev->TestCooperativeLevel() == D3DERR_DEVICENOTRESET ) 
		{
			// DX8 says it's ok to reset the device now...

			// Notify modules that we're about to reset the device...
			_CallWindowCallbackFunctions( FDX8VID_EVENT_PRE_RESET );

			// Destroy our depth/stencil and back buffers...
			_ReleaseOffscreenSurfaces();
			FDX8_SAFE_RELEASE( FDX8_pSurfDepthStencil );
			FDX8_SAFE_RELEASE( FDX8_pSurfBack );

			HRESULT hr = FDX8_pDev->Reset( &_PresentationParms );	// PC port: logged
			DEVPRINTF( "fvid: the device was lost, and reset (%08x).\n", (u32)hr );
			if( FAILED( hr ) ) 
			{
				// Catastrophic failure. We have no choice but to
				// shut down the video window and report back a failure
				// to the game.
				//
				// At this point, the only D3D operations that the engine
				// can use is ->Release(). We set fdx8vid_bResetting
				// to indicate this.

				_bDeviceLost = FALSE;

				fdx8vid_bResetting = TRUE;
				fvid_DestroyWindow();
				fdx8vid_bResetting = FALSE;

				return FALSE;
			}

			// Recreate our depth/stencil and back buffers...
			FDX8_pDev->GetBackBuffer( 0, D3DBACKBUFFER_TYPE_MONO, &FDX8_pSurfBack );
			FDX8_pDev->GetDepthStencilSurface( &FDX8_pSurfDepthStencil );
			_AcquireOffscreenSurfaces();
			if( Fang_ConfigDefs.fVid_UnitGamma != 0.5f && !( FVid_Mode.nFlags & FVID_MODEFLAG_WINDOWED ) ) {
				_ApplyGammaRamp( FMATH_MIN( FMATH_MAX( Fang_ConfigDefs.fVid_UnitGamma, 0.0f ), 1.0f ) );	// PC port: brightness option
			}

			_TellWindowPicture();	// PC port

			// Notify modules that we're done resetting...
			fdx8_InitD3DState();
			_CallWindowCallbackFunctions( FDX8VID_EVENT_POST_RESET );

			_bDeviceLost = FALSE;
		}
	}
#else
/*
	while ( TRUE )
	{
		if ( _bBufferVSyncHit[_nXBPresentCalls & 0x01] )
		{
			_bBufferVSyncHit[_nXBPresentCalls & 0x01] = FALSE;
			break;
		}
	}
	_nXBPresentCalls++;
*/
	FDX8_pDev->Present( NULL, NULL, NULL, NULL );
#endif

	FVid_nSwapCounter++;

	return TRUE;
}


#if FANG_PLATFORM_XB
//
//
//
void _XboxSwapCallback( D3DSWAPDATA *pData )
{
	_bBufferSwapReady[(pData->Swap & 0x01)] = TRUE;
	_nXBSwapCallbackHit++;
}


//
//
//
void _XboxVBlankCallback( D3DVBLANKDATA *pData )
{
	_bBufferVSyncHit[(pData->Swap & 0x01)] = TRUE;
}
#endif // FANG_PLATFORM_XB


//
//
//
static BOOL _CreateWindow( void ) 
{
	DWORD nClearFlags;

//	D3DPERF_SetShowFrameRateInterval( 5000 );
//	D3DPERF_GetStatistics()->m_dwDumpFPSInfoMask |= D3DPERF_DUMP_FPS_PERFPROFILE;

	_bDeviceLost = FALSE;

	// PC port: a window has the format of the desktop, and full screen always this one
	_CurVidModeInfo.DisplayMode.Format = D3DFMT_X8R8G8B8;
	if( ( FVid_Mode.nFlags & FVID_MODEFLAG_WINDOWED ) &&
		FDX8_pD3D->GetAdapterDisplayMode( _CurAdapterInfo.nD3DAdapterIndex, &_CurVidModeInfo.DisplayMode ) != D3D_OK )
	{
		// Trouble obtaining the current display mode...
		return FALSE;
	}
	_CurVidModeInfo.nDepthFormat = _ChooseDepthFormat( &FVid_Mode.nDepthBits, &FVid_Mode.nStencilBits );
	if( _CurVidModeInfo.nDepthFormat == D3DFMT_UNKNOWN )
	{
		DEVPRINTF( "fvid: Direct3D has no depth buffer for the format %d.\n", (int)_CurVidModeInfo.DisplayMode.Format );
		return FALSE;
	}
	_CurVidModeInfo.VidMode = FVid_Mode;
	FVid_Win.VidMode.nDepthBits = FVid_Mode.nDepthBits;
	FVid_Win.VidMode.nStencilBits = FVid_Mode.nStencilBits;

	if( FAILED( FDX8_pD3D->GetDeviceCaps( _CurAdapterInfo.nD3DAdapterIndex, _D3DDevType, &_DeviceCaps ) ) ) 
	{
		// Could not retrieve device caps. Skip this adapter...
		return FALSE;
	}

	// PC port: a borderless window covers the monitor ("borderless fullscreen"). Alt-tab is
	// instant and never loses the device. The scene is scaled into it, see below.
	FWindowDesc_t WindowDesc;
	WindowDesc.nKind = !( FVid_Mode.nFlags & FVID_MODEFLAG_WINDOWED ) ? FWINDOW_KIND_FULLSCREEN :
					   ( Fang_ConfigDefs.bVid_BorderlessWindow ? FWINDOW_KIND_BORDERLESS : FWINDOW_KIND_WINDOWED );
	WindowDesc.nWidth = FVid_Mode.nPixelsAcross;
	WindowDesc.nHeight = FVid_Mode.nPixelsDown;
	WindowDesc.pszTitle = FVid_Win.szWindowTitle;
	WindowDesc.hMonitor = _hMonitor;
	WindowDesc.hInstance = FVid_Win.hInstance;
	WindowDesc.nIconID = FVid_Win.nIconIDI;
	if( !fwindow_Create( &WindowDesc ) )
	{
		return FALSE;
	}
	HWND hWnd = (HWND)fwindow_GetHandle();

	FDX8Vid_nBackBufferMultisampleType = _GetMultiSampleType( &_CurAdapterInfo, &_CurVidModeInfo, &FVid_Win.fUnitFSAA );

	if ( fsysinfo_GetCapabilities() & FSYSINFO_VIDEO_PAL_60HZ )
	{
		// This will handle PAL-60
		_nRefreshRate = 60;
	}
	else
	{
		_nRefreshRate = D3DPRESENT_RATE_DEFAULT;
	}

	// PC port: windowed mode used 0 here, which DX8 required but D3D9 reads as
	// D3DPRESENT_INTERVAL_DEFAULT - wait for vsync - so a window was always
	// capped to the refresh rate. D3D9 honours the interval in a window too.
	_nPresentationInterval = _ComputePresentationInterval( &FVid_Win.nSwapInterval, &_DeviceCaps );

#if FANG_PLATFORM_WIN
	if( _DeviceCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT ) 
	{
		//_nBehaviorFlags = D3DCREATE_MIXED_VERTEXPROCESSING;
		_nBehaviorFlags = D3DCREATE_HARDWARE_VERTEXPROCESSING;
	} 
	else 
	{
		_nBehaviorFlags = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
	}
#else
	_nBehaviorFlags = D3DCREATE_HARDWARE_VERTEXPROCESSING;
#endif

	FANG_ZEROSTRUCT( _PresentationParms );

	if( FVid_Mode.nFlags & FVID_MODEFLAG_WINDOWED ) 
	{
		u32 nWidth, nHeight;	// PC port
		fwindow_GetSize( &nWidth, &nHeight );
		_PresentationParms.BackBufferWidth = nWidth;
		_PresentationParms.BackBufferHeight = nHeight;
	}
	else 
	{
		_PresentationParms.BackBufferWidth = FVid_Mode.nPixelsAcross;
		_PresentationParms.BackBufferHeight = FVid_Mode.nPixelsDown;
	}

	// PC port: every viewport is sized from FVid_Mode (see fdx8viewport.cpp).
	// A windowed back buffer follows the client area, which Windows clamps to
	// the desktop, and a render scale multiplies the mode; either way the scene
	// is drawn offscreen at the requested size and scaled into the back buffer
	// (see _AcquireOffscreenSurfaces). The scaling needs a plain back buffer,
	// so the multisampling the player asked for is applied to the offscreen
	// target instead - dropping it here is what made the AA setting look
	// like it did nothing whenever a render scale was set.
	{
		u32 nRenderScale = ( Fang_ConfigDefs.nVid_RenderScale == 2 ) ? 2 : 1;
		_nOffscreenMultisampleType = D3DMULTISAMPLE_NONE;
		_nRenderWidth = (u32)FVid_Mode.nPixelsAcross * nRenderScale;
		_nRenderHeight = (u32)FVid_Mode.nPixelsDown * nRenderScale;
		_bOffscreenWanted = ( _nRenderWidth != _PresentationParms.BackBufferWidth || _nRenderHeight != _PresentationParms.BackBufferHeight );
		if( _nRenderWidth > 0xffff || _nRenderHeight > 0xffff ) {
			_bOffscreenWanted = FALSE;
		}

		if( _bOffscreenWanted ) {
			DEVPRINTF( "fvid: rendering at %ux%u, scaled into a %ux%u back buffer (render scale %u).\n",
					   _nRenderWidth, _nRenderHeight, _PresentationParms.BackBufferWidth, _PresentationParms.BackBufferHeight, nRenderScale );
			// Multisampling moves to the offscreen target: that is what the
			// scene is drawn into, while the back buffer is only the
			// destination of a StretchRect and has to stay plain.
			_nOffscreenMultisampleType = FDX8Vid_nBackBufferMultisampleType;
			FDX8Vid_nBackBufferMultisampleType = D3DMULTISAMPLE_NONE;
		}
	}

	_PresentationParms.BackBufferFormat = _CurVidModeInfo.DisplayMode.Format;
#if FANG_PLATFORM_WIN
	// PC port: level fog is blended from destination alpha - the first diffuse
	// pass writes each pixel's fog amount into the colour buffer's alpha and
	// fsh_RenderFogPass() lerps toward the fog colour by it. The display modes
	// are X8R8G8B8, whose back buffer has no alpha (DESTALPHA reads 1, which
	// would paint the whole scene the fog colour), so ask for A8R8G8B8 where the
	// card takes it. The offscreen target copies this format.
	FDX8Vid_bDestAlpha = FALSE;
	if( _PresentationParms.BackBufferFormat == D3DFMT_X8R8G8B8 )
	{
		BOOL bWindowed = !!(FVid_Mode.nFlags & FVID_MODEFLAG_WINDOWED);
		if( SUCCEEDED( FDX8_pD3D->CheckDeviceType( _CurAdapterInfo.nD3DAdapterIndex, _D3DDevType, D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8, bWindowed ) ) &&
			SUCCEEDED( FDX8_pD3D->CheckDepthStencilMatch( _CurAdapterInfo.nD3DAdapterIndex, _D3DDevType, D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8, _CurVidModeInfo.nDepthFormat ) ) &&
			( FDX8Vid_nBackBufferMultisampleType == D3DMULTISAMPLE_NONE ||
			  SUCCEEDED( FDX8_pD3D->CheckDeviceMultiSampleType( _CurAdapterInfo.nD3DAdapterIndex, _D3DDevType, D3DFMT_A8R8G8B8, bWindowed, FDX8Vid_nBackBufferMultisampleType ) ) ) )
		{
			_PresentationParms.BackBufferFormat = D3DFMT_A8R8G8B8;
			FDX8Vid_bDestAlpha = TRUE;
		}
	}
	else if( _PresentationParms.BackBufferFormat == D3DFMT_A8R8G8B8 )
	{
		FDX8Vid_bDestAlpha = TRUE;
	}
	DEVPRINTF( "fvid: back buffer %s destination alpha.\n", FDX8Vid_bDestAlpha ? "has" : "has no" );
#endif
	_PresentationParms.BackBufferCount = 1;
	_PresentationParms.MultiSampleType = FDX8Vid_nBackBufferMultisampleType;
	_PresentationParms.SwapEffect = D3DSWAPEFFECT_DISCARD;
	_PresentationParms.hDeviceWindow = hWnd;
	_PresentationParms.Windowed = !!(FVid_Mode.nFlags & FVID_MODEFLAG_WINDOWED);
	_PresentationParms.EnableAutoDepthStencil = TRUE;
	_PresentationParms.AutoDepthStencilFormat = _CurVidModeInfo.nDepthFormat;
#if FANG_PLATFORM_WIN
	// PC port: D3D9 refuses a lockable back buffer together with multisampling.
	// Nothing locks it any more (movies draw through a texture, screenshots
	// read back through GetRenderTargetData), so only ask for it without AA.
	_PresentationParms.Flags = ( FDX8Vid_nBackBufferMultisampleType == D3DMULTISAMPLE_NONE ) ? D3DPRESENTFLAG_LOCKABLE_BACKBUFFER : 0;
	DEVPRINTF( "fvid: multisample type %d (unit FSAA %.3f).\n", (int)FDX8Vid_nBackBufferMultisampleType, FVid_Win.fUnitFSAA );
#else
	_PresentationParms.Flags = 0;
#endif
	_PresentationParms.FullScreen_RefreshRateInHz = _nRefreshRate;
	_PresentationParms.FullScreen_PresentationInterval = _nPresentationInterval;

#if FANG_PLATFORM_XB
	FDX8_pD3D->SetPushBufferSize( (DWORD)(1.5f * 1024.f * 1024.f), 64 * 1024 );
#endif

	if( FAILED( FDX8_pD3D->CreateDevice( _CurAdapterInfo.nD3DAdapterIndex, _D3DDevType, hWnd, _nBehaviorFlags, &_PresentationParms, &FDX8_pDev ) ) ) {
#if FANG_PLATFORM_WIN
		fwindow_Destroy();
		return FALSE;
	}
	else
	{
		_D3DSubclassedWndProc = (WNDPROC)SetWindowLongPtr(hWnd, GWLP_WNDPROC,(LONG_PTR) _UnSubclassD3DsWndProc);
#endif
	}


	FDX8_pDev->GetBackBuffer( 0, D3DBACKBUFFER_TYPE_MONO, &FDX8_pSurfBack );
	FDX8_pDev->GetDepthStencilSurface( &FDX8_pSurfDepthStencil );
	FDX8_pDev->GetDeviceCaps( &FDX8_Caps );
	_AcquireOffscreenSurfaces();

	// PC port: anisotropic filtering option (applied by the shim wherever the
	// engine asks for bilinear minification).
	{
		u32 nAnisotropy = Fang_ConfigDefs.nTex_MaxAnisotropy;
		if( !( FDX8_Caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC ) ) {
			nAnisotropy = 1;
		}
		FMATH_CLAMPMAX( nAnisotropy, (u32)FDX8_Caps.MaxAnisotropy );
		fdx9_SetMaxAnisotropy( nAnisotropy );
		DEVPRINTF( "fvid: anisotropic filtering %ux (requested %u, device max %u).\n", nAnisotropy > 1 ? nAnisotropy : 1, Fang_ConfigDefs.nTex_MaxAnisotropy, (u32)FDX8_Caps.MaxAnisotropy );
	}

	// PC port: brightness option. D3D9 applies a gamma ramp only in exclusive
	// fullscreen, so windowed and borderless modes ignore it.
	if( Fang_ConfigDefs.fVid_UnitGamma != 0.5f && !( FVid_Mode.nFlags & FVID_MODEFLAG_WINDOWED ) ) {
		f32 fUnitGamma = Fang_ConfigDefs.fVid_UnitGamma;
		FMATH_CLAMP( fUnitGamma, 0.0f, 1.0f );
		_ApplyGammaRamp( fUnitGamma );
		DEVPRINTF( "fvid: gamma %.2f (0.5 = normal).\n", fUnitGamma );
	}
	FDX8_pSurfBack->GetDesc( &FDX8_BackDesc );
	FDX8_pSurfDepthStencil->GetDesc( &FDX8_DepthStencilDesc );

	// PC port: the engine draws at whatever FDX8_pSurfBack really is.
	FVid_Mode.nPixelsAcross = (u16)FDX8_BackDesc.Width;
	FVid_Mode.nPixelsDown = (u16)FDX8_BackDesc.Height;
	FVid_Win.VidMode.nPixelsAcross = FVid_Mode.nPixelsAcross;
	FVid_Win.VidMode.nPixelsDown = FVid_Mode.nPixelsDown;

	_TellWindowPicture();	// PC port
	FVid_bOnline = TRUE;

	_bBeginEndCalled = FALSE;
	FVid_bBegin = FALSE;
	FVid_nFrameCounter = 1;
	FVid_nRenderFrameCounter = 1;	// PC port

	// Clear back color, depth, and stencil buffers...
	nClearFlags = D3DCLEAR_TARGET;
	if( FVid_Mode.nStencilBits ) 
	{
		nClearFlags |= D3DCLEAR_STENCIL;
	}
	if( FVid_Mode.nDepthBits ) 
	{
		nClearFlags |= D3DCLEAR_ZBUFFER;
	}
	FDX8_pDev->Clear( 0, NULL, nClearFlags, 0, FVid_Mode.nDepthBits ? 1.0f : 0.0f, 0 );

#if FANG_PLATFORM_XB
//	D3DPERF_SetShowFrameRateInterval( 960 );
	_bBufferSwapReady[0] = _bBufferSwapReady[1] = TRUE;
	_bBufferVSyncHit[0] = _bBufferVSyncHit[1] = TRUE;

	_nXBSwapCallbackHit = _nXBPresentCalls = 0;
	FDX8_pDev->SetSwapCallback( _XboxSwapCallback );
	FDX8_pDev->SetVerticalBlankCallback( _XboxVBlankCallback );
#endif

	FDX8_pDev->GetGammaRamp( &_GammaRamp );

	u32 i;
	f32 fValue;
	for ( i = 0; i < 128; i++ )
	{
		fValue = 127.f * ((f32)i/127.f * (f32)i/127.f);
		_GammaRamp.red[i] = (u8)fValue;
		_GammaRamp.green[i] = (u8)fValue;
		_GammaRamp.blue[i] = (u8)fValue;

		_GammaRamp.red[255-i] = 255 - (u8)fValue;
		_GammaRamp.green[255-i] = 255 - (u8)fValue;
		_GammaRamp.blue[255-i] = 255 - (u8)fValue;
	}

//	FDX8_pDev->SetGammaRamp( 0, &_GammaRamp );

	return TRUE;
}


//
//
//
static void _DestroyWindow( void ) 
{
#if FANG_PLATFORM_WIN
	// restore the WndProc:
	if (_D3DSubclassedWndProc)
		SetWindowLongPtr((HWND)fwindow_GetHandle(), GWLP_WNDPROC,(LONG_PTR) _D3DSubclassedWndProc);
#endif 

	FVid_bOnline = FALSE;

	_ReleaseOffscreenSurfaces();
	FDX8_SAFE_RELEASE( FDX8_pSurfDepthStencil );
	FDX8_SAFE_RELEASE( FDX8_pSurfBack );
	u32 nCnt=0;
	if (FDX8_pDev)
	{
		do
		{
			nCnt = FDX8_pDev->Release();
		} while (nCnt);
	}
	if (FDX8_pD3D)
	{
		/*do
		{
			nCnt = FDX8_pD3D->Release();
		} while (nCnt);*/
		// NKM - I added the FDX8_SAFE_RELEASE() since in Release mode the nCnt was always 1
		FDX8_SAFE_RELEASE( FDX8_pD3D );
	}
	//FDX8_SAFE_RELEASE( FDX8_pDev );
    //FDX8_SAFE_RELEASE( FDX8_pD3D );

	fwindow_Destroy();

	_ClearVideoData();
}


//
//
//
static int _FindWindowCallbackFunction( FDX8VidWindowCallback_t *pFcnWindowCallback ) 
{
	int i;

	for( i=0; i<_nWindowCallbackCount; i++ ) 
	{
		if( _ppFcnWindowCallbackTable[i] == pFcnWindowCallback ) 
		{
			// Found it...
			return i;
		}
	}

	// Not found...

	return -1;
}


//
//
//
static BOOL _CallWindowCallbackFunctions( FDX8VidEvent_e nEvent ) 
{
	BOOL bCallInReverseOrder;
	int i;

	if( nEvent == FDX8VID_EVENT_WINDOW_CREATED ) 
	{
		_MasterResFrame = fres_GetFrame();
	} 
	else if( nEvent == FDX8VID_EVENT_WINDOW_DESTROYED ) 
	{
		fres_ReleaseFrame( _MasterResFrame );
	}

	bCallInReverseOrder = (nEvent==FDX8VID_EVENT_WINDOW_DESTROYED || nEvent==FDX8VID_EVENT_PRE_RESET );

	if( !bCallInReverseOrder ) 
	{
		// Callback in forward order...

		for( i=0; i<_nWindowCallbackCount; i++ ) 
		{
			if( !(_ppFcnWindowCallbackTable[i])( nEvent ) ) 
			{
				// Callback returned an error...

				// If that was a window-created event, call the already-visited
				// functions with the window-destroyed event. Otherwise, ignore
				// the return code...
				if( nEvent == FDX8VID_EVENT_WINDOW_CREATED ) 
				{
					fres_ReleaseFrame( _MasterResFrame );

					for( i--; i>=0; i-- ) 
					{
						(_ppFcnWindowCallbackTable[i])( FDX8VID_EVENT_WINDOW_DESTROYED );
					}

					return FALSE;
				}
			}
		}
	} 
	else 
	{
		// Callback in reverse order...

		for( i=_nWindowCallbackCount-1; i>=0; i-- ) 
		{
			(_ppFcnWindowCallbackTable[i])( nEvent );
		}
	}

	return TRUE;
}


#if FANG_PLATFORM_WIN

//
//
//
static LRESULT CALLBACK _UnSubclassD3DsWndProc( HWND hWnd, UINT nMsg, WPARAM wParam, LPARAM lParam ) {
	switch (nMsg) {
	case WM_ACTIVATEAPP:
		// PC port: only while debugging. Denying deactivation also stopped D3D
		// from minimizing exclusive fullscreen on alt-tab, trapping the player.
		if (wParam == 0 && IsDebuggerPresent()) {	// by snooping and denying ActivateApp(FALSE), I allow fullscreen debugging with multimon
			return 0;		// reference: http://discuss.microsoft.com/SCRIPTS/WA-MSD.EXE?A2=ind0305c&L=directxdev&D=1&P=10583
		}
	default:
		return	CallWindowProc(_D3DSubclassedWndProc,hWnd, nMsg, wParam, lParam );
	}
}

#endif
