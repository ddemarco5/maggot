//////////////////////////////////////////////////////////////////////////////////////
// fwindow.h - Canine's game window.
//
// TODO: Move the window itself here, with its mouse and the list of display modes (step 5c
// in docs/PORT_PLAN.md). Until then, these are in Lib/Fang2/dx/fdx8vid.cpp.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FWINDOW_H_
#define _FWINDOW_H_ 1

#include "fang.h"


// These need fvid to be online, because it makes the window.

// On Windows, this is the HWND.
extern void *fwindow_GetHandle( void );

// FALSE also if the window is minimized.
extern BOOL fwindow_HaveFocus( void );

// Shows or hides the mouse cursor over the window.
extern void fwindow_EnableCursor( BOOL bEnable );

// From a place in the window, like the mouse, to the pixels that fvid draws to. The result
// can be outside the picture. FALSE if there is no window, or it has no size.
extern BOOL fwindow_ClientToRenderPixels( s32 nClientX, s32 nClientY, f32 *pfX, f32 *pfY );

#endif
