//////////////////////////////////////////////////////////////////////////////////////
// fwindow.h - Canine's game window, with its focus and mouse cursor.
//
// The renderer makes the window when the game calls fvid_CreateWindow, and draws in it.
// There is one window at a time, and it belongs to the thread that made it.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FWINDOW_H_
#define _FWINDOW_H_ 1

#include "fang.h"


typedef enum {
	FWINDOW_KIND_WINDOWED,		// With a title bar
	FWINDOW_KIND_BORDERLESS,	// Covers the monitor, whatever size is asked for
	FWINDOW_KIND_FULLSCREEN		// For a renderer that takes over the monitor itself
} FWindowKind_e;

typedef struct {
	FWindowKind_e nKind;
	u32 nWidth, nHeight;		// Of the inside, without the title bar
	cchar *pszTitle;

	// On Windows, an HMONITOR, an HINSTANCE, and the number of an icon in there (0 for none).
	void *hMonitor;
	void *hInstance;
	u32 nIconID;
} FWindowDesc_t;

// Where the picture is in the window. The renderer may draw at another size than the window
// has, and leave black bars beside it.
typedef struct {
	u32 nBackWidth, nBackHeight;	// What fills the window
	s32 nLeft, nTop;				// The picture in there
	u32 nWidth, nHeight;
	u32 nRenderWidth, nRenderHeight;// The size it is drawn at, which is that of FVid_Mode
} FWindowPicture_t;


// For renderers.
extern BOOL fwindow_Create( const FWindowDesc_t *pDesc );
extern void fwindow_Destroy( void );

// This can be smaller than what was asked for, because Windows keeps a window with a title bar
// inside the desktop.
extern void fwindow_GetSize( u32 *pnWidth, u32 *pnHeight );

// Tells where the mouse is pointing. Until this is called, fwindow_ClientToRenderPixels
// returns FALSE.
extern void fwindow_SetPicture( const FWindowPicture_t *pPicture );


// For everyone. Without a window, these return NULL or FALSE, and do nothing.

// On Windows, this is the HWND.
extern void *fwindow_GetHandle( void );

// The game doesn't draw while this is TRUE. It also is when another window is active, apart
// from games in full screen.
extern BOOL fwindow_IsMinimized( void );

// FALSE also if the window is minimized.
extern BOOL fwindow_HaveFocus( void );

// The player clicked the X, or pressed Alt+F4. The window stays until fwindow_Destroy.
extern BOOL fwindow_WasClosed( void );

// Shows or hides the mouse cursor over the window. It's always hidden in full screen.
extern void fwindow_EnableCursor( BOOL bEnable );

// From a place in the window, like the mouse, to the pixels that fvid draws to. The result
// can be outside the picture.
extern BOOL fwindow_ClientToRenderPixels( s32 nClientX, s32 nClientY, f32 *pfX, f32 *pfY );

#endif
