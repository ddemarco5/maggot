//////////////////////////////////////////////////////////////////////////////////////
// fwindow.h - Canine's game window.
//
// TODO: Move the window itself here, with its mouse and the list of display modes (step 5c
// in docs/PORT_PLAN.md). Until then, these are in Lib/Fang2/dx/fdx8vid.cpp.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FWINDOW_H_
#define _FWINDOW_H_ 1

#include "fang.h"


// Both need fvid to be online, because it makes the window.

// On Windows, this is the HWND.
extern void *fwindow_GetHandle( void );

// FALSE also if the window is minimized.
extern BOOL fwindow_HaveFocus( void );

#endif
