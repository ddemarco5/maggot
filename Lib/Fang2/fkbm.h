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

// Call each frame a text field has focus (the profile name screen). Letter,
// digit, punctuation, space, Backspace and Enter keys then stop acting as pad
// buttons and are delivered as characters by fkbm_ReadTypedChar() ('\b' for
// Backspace, '\r' for Enter); arrows, Escape and the mouse keep their bindings.
extern void fkbm_UseTextEntry( void );
extern wchar fkbm_ReadTypedChar( void );	// 0 when nothing is waiting

// Called by the game window's WM_CHAR handler (fdx8vid).
extern void fkbm_OnWindowChar( u32 nChar );

// Menus that work with the mouse call this each frame: a pointer is drawn over
// the game (Windows' cursor is hidden over the window) and the queries below
// report it. Positions are render pixels - the units of the default 2D
// viewport and of ftext_GetQueuedLetterBounds().
extern void fkbm_UseMenuPointer( void );
extern BOOL fkbm_GetMenuPointer( f32 *pfX, f32 *pfY );	// FALSE when not over the game window
extern BOOL fkbm_HasMenuPointerMoved( void );			// since the previous tick - a still mouse leaves keyboard/pad navigation alone
extern BOOL fkbm_WasMenuClicked( u32 nButton );			// pressed since the previous tick: 0 = left, 1 = right
extern void fkbm_ConsumeMenuClicks( void );				// a menu that took this tick's clicks hides them from menus that work after it

// Screens with nothing to point at ("press A to continue", movies, language
// select) call this each frame: a left click then presses the pad's A button.
extern void fkbm_UseClickAsAccept( void );

// Button prompts: TRUE while the keyboard or mouse was used more recently than
// a controller (the default until a controller button is pressed). fpadio
// reports controller presses with fkbm_NoteGamepadInput().
extern BOOL fkbm_IsKeyboardLastUsed( void );
extern void fkbm_NoteGamepadInput( void );

// The key to name in a prompt for a pad input (FPADIO_INPUT_*, pressed the
// positive way), spelled for the player ("Space", "Left Mouse"), or NULL when
// no key produces it. nSets: the bindings the prompt is shown under; with both,
// a key that works in both is preferred, then the gameplay one.
#define FKBM_PROMPT_GAMEPLAY	0x1
#define FKBM_PROMPT_MENU		0x2
#define FKBM_PROMPT_BOTH		( FKBM_PROMPT_GAMEPLAY | FKBM_PROMPT_MENU )
extern cwchar *fkbm_GetPromptKeyName( u32 nPadInput, u32 nSets );
extern u32 fkbm_GetBindingsGeneration( void );	// changes whenever the bindings are (re)loaded

// Binding table queries, for a remapping UI (the ma_win shell's Keyboard &
// Mouse dialog). Work without fkbm_Install(). Codes are Windows virtual keys
// below 0x100, then the mouse codes below.
#define FKBM_CODE_MOUSE1		0x100	// Mouse1..Mouse5 = 0x100..0x104
#define FKBM_CODE_WHEEL_UP		0x110
#define FKBM_CODE_WHEEL_DOWN	0x111
#define FKBM_CODE_COUNT			0x120

#define FKBM_INI_FILENAME			"controls.ini"
#define FKBM_INI_SECTION_BINDINGS	"Bindings"
#define FKBM_INI_SECTION_MENU		"MenuBindings"
#define FKBM_INI_SECTION_MOUSE		"Mouse"
#define FKBM_MAX_BINDINGS_PER_ACTION	4

extern u32 fkbm_GetActionCount( BOOL bMenuSet );
extern cchar *fkbm_GetActionName( BOOL bMenuSet, u32 nAction );		// the controls.ini key
extern cchar *fkbm_GetActionDefault( BOOL bMenuSet, u32 nAction );	// comma separated key names
extern cchar *fkbm_GetCodeName( u32 nCode );		// controls.ini spelling, or NULL if the code can't be bound
extern u32 fkbm_ParseCodeName( cchar *pszName );	// 0 if unknown
extern BOOL fkbm_GetIniPath( char *pszPath, u32 nPathSize );		// controls.ini beside the executable

#endif	// FANG_PLATFORM_WIN

#endif	// _FKBM_H_
