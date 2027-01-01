//////////////////////////////////////////////////////////////////////////////////////
// fdx8vid.h - Fang video system module (DX8 version).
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
// 10/02/00 Ranck       Created.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDX8VID_H_
#define _FDX8VID_H_ 1

#include "fang.h"
#include "fdx8.h"
#include "fvid.h"


typedef enum {
	FDX8VID_EVENT_WINDOW_CREATED,
	FDX8VID_EVENT_WINDOW_DESTROYED,
	FDX8VID_EVENT_PRE_RESET,
	FDX8VID_EVENT_POST_RESET,

	FDX8VID_EVENT_COUNT,
} FDX8VidEvent_e;


// Modules may register a window creation/destruction callback function with the
// video system. When the window is created, the video system calls, in order of
// registration, each registered callback function passing bCreated=TRUE. The
// callback function must return TRUE if it wishes to permit the window to be
// created, or FALSE if the window should not be created. When the window is
// destroyed, the video system calls, in revers-order of registration, each
// registered callback function passing bCreated=FALSE. In this case the value
// returned by the callback function is ignored.
typedef BOOL FDX8VidWindowCallback_t( FDX8VidEvent_e nEvent );


extern D3DMULTISAMPLE_TYPE FDX8Vid_nBackBufferMultisampleType;
extern BOOL FDX8Vid_bDestAlpha;
extern BOOL fdx8vid_bResetting;	// TRUE: Only ->Release() may be used


extern void fdx8vid_RegisterWindowCallbackFunction( FDX8VidWindowCallback_t *pFcnWindowCallback );
extern void fdx8vid_UnregisterWindowCallbackFunction( FDX8VidWindowCallback_t *pFcnWindowCallback );
extern BOOL fdx8vid_IsWindowCallbackFunctionRegistered( FDX8VidWindowCallback_t *pFcnWindowCallback );

extern BOOL fdx8vid_CheckDeviceFormat( DWORD nUsageFlags, D3DRESOURCETYPE nResourceType, D3DFORMAT nFormatToCheck );
extern BOOL fdx8vid_CheckDepthStencilMatch( D3DFORMAT nColorFormat, D3DFORMAT nDepthStencilFormat );

// PC port: the window itself is in Canine (fwindow.h)
extern BOOL fdx8vid_IsDeviceLost( void );

#endif

