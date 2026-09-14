//////////////////////////////////////////////////////////////////////////////////////
// fkbm.h - PC keyboard and mouse input (PC port).
//
// Keyboard keys and mouse buttons are bound to the Xbox pad's inputs and merged
// into port 0 by fpadio, so every menu and gameplay action works without game
// code changes. Mouse movement is read through Raw Input and delivered as a
// per-frame delta that the player's bot turns into view rotation directly
// (see CBot::HandleYawMovement), with no stick acceleration.
//
// Bindings and mouse settings live in controls.ini beside the executable; a
// default file is written on first run.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FKBM_H_
#define _FKBM_H_ 1

#include "fang.h"
#include "fpadio.h"

#if FANG_PLATFORM_WIN

extern BOOL fkbm_Install( void );
extern void fkbm_Uninstall( void );
extern BOOL fkbm_IsInstalled( void );

// Fills pafInputValues (FPADIO_MAX_INPUTS, Xbox layout) from bound keys and
// mouse buttons. Returns TRUE if any binding is active this sample. Called
// from the pad sampling thread.
extern BOOL fkbm_SamplePad( f32 *pafInputValues );

// Main thread, once per frame: latches the mouse movement since the previous
// call and updates cursor capture from the previous frame's request.
extern void fkbm_BeginFrame( void );

// This frame's mouse look, in radians (positive = turn right / look down,
// before the game's invert-look option), already scaled by sensitivity.
extern f32 fkbm_GetLookYawRads( void );
extern f32 fkbm_GetLookPitchRads( void );

// Call each frame gameplay consumes mouse look; the cursor is hidden and
// confined to the game window while requests keep coming.
extern void fkbm_RequestMouseCapture( void );

// Call each frame a menu has input focus. Keys then use controls.ini
// [MenuBindings] (Escape = B/back, Enter = A, wheel = up/down) instead of the
// gameplay [Bindings], until a frame passes without a call.
extern void fkbm_UseMenuBindings( void );

#endif	// FANG_PLATFORM_WIN

#endif	// _FKBM_H_
