//////////////////////////////////////////////////////////////////////////////////////
// menumouse.h - PC port: mouse pointer support for the game's menus.
//
// Menus register clickable regions while they draw (a target: a rectangle in
// render pixels, what it does, and which item it selects) and read the mouse
// against the last completed frame's regions while they work:
//
//   draw:  menumouse_AddLetters( context, nFirstLetter, MENUMOUSE_ITEM, nIndex )
//          right after the ftext_Printf that drew the item, where nFirstLetter
//          was ftext_GetQueuedLetterCount() before it;
//   work:  menumouse_Poll( context, &Input ) - hover moves the selection when
//          the mouse moves, a left click on an item or button acts, a right
//          click is Back.
//
// A context number keeps one screen's regions from being read by another (a
// screen can change between drawing and the next tick). The game loop brackets
// every draw with menumouse_BeginDraw/EndDraw. Without keyboard and mouse
// (fkbm) everything here does nothing.
//////////////////////////////////////////////////////////////////////////////////////
#ifndef _MENUMOUSE_H_
#define _MENUMOUSE_H_ 1

#include "fang.h"

typedef enum {
	MENUMOUSE_ITEM = 0,		// selects nIndex; clicking it accepts
	MENUMOUSE_ACCEPT,		// an A button prompt
	MENUMOUSE_BACK,			// a B button prompt
	MENUMOUSE_BUTTON_X,
	MENUMOUSE_BUTTON_Y,
	MENUMOUSE_LEFT,			// steps a value or page left (nIndex: the item it belongs to, or -1)
	MENUMOUSE_RIGHT,
	MENUMOUSE_UP,			// scrolls a list
	MENUMOUSE_DOWN,
	MENUMOUSE_SLIDER,		// a bar set by where it is clicked (nIndex: the owner's slider slot)

	MENUMOUSE_KIND_COUNT
} MenuMouse_Kind_e;

typedef struct {
	BOOL bOverTarget;		// the pointer is over one of the context's targets
	MenuMouse_Kind_e eKind;	// ...of this kind
	s32 nIndex;				// ...selecting this item (MENUMOUSE_ITEM)
	BOOL bMoved;			// the pointer moved since the previous tick
	BOOL bLeftClick, bRightClick;
	BOOL bContextHasItems;	// the context registered MENUMOUSE_ITEM targets last frame
	f32 fPointerX, fPointerY;	// render pixels, when bOverTarget
	f32 fTargetX0, fTargetX1;	// the hit target's horizontal extent
} MenuMouse_Input_t;

// Context numbers: build them from a tag and a screen number.
#define MENUMOUSE_CONTEXT( nTag, nScreen )	( ( (u32)(nTag) << 16 ) | ( (u32)(nScreen) & 0xffff ) )

extern void menumouse_BeginDraw( void );
extern void menumouse_EndDraw( void );

extern void menumouse_AddRect( u32 nContext, f32 fX0, f32 fY0, f32 fX1, f32 fY1, MenuMouse_Kind_e eKind, s32 nIndex );
// The letters queued since nFirstLetter; fGrowLeft widens the region leftwards
// by that many letter heights (for a button icon beside its label).
extern BOOL menumouse_AddLetters( u32 nContext, u32 nFirstLetter, MenuMouse_Kind_e eKind, s32 nIndex, f32 fGrowLeft=0.0f );

// Makes the MENUMOUSE_ITEM targets nContext registered this frame all span
// their joint width - so a whole row is
// clickable, not only its label.
extern void menumouse_WidenItemRows( u32 nContext );

// Work side. Returns FALSE (and clears *pInput) when there is no mouse.
extern BOOL menumouse_Poll( u32 nContext, MenuMouse_Input_t *pInput );

#endif
