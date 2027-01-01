//////////////////////////////////////////////////////////////////////////////////////
// fdx8kbm.cpp - PC keyboard and mouse input (PC port). See fkbm.h.
//////////////////////////////////////////////////////////////////////////////////////

#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "fang.h"
#include "fmath.h"
#include "fclib.h"
#include "fpadio.h"
#include "fkbm.h"
#include "fwindow.h"
#include "fvid.h"
#include "ftext.h"	// PC port: menu pointer drawing

#define _INI_FILENAME			FKBM_INI_FILENAME
#define _INI_SECTION_BINDINGS	FKBM_INI_SECTION_BINDINGS
#define _INI_SECTION_MENU_BINDINGS	FKBM_INI_SECTION_MENU
#define _INI_SECTION_MOUSE		FKBM_INI_SECTION_MOUSE

#define _CODE_MOUSE_BUTTON_1	FKBM_CODE_MOUSE1
#define _CODE_WHEEL_UP			FKBM_CODE_WHEEL_UP
#define _CODE_WHEEL_DOWN		FKBM_CODE_WHEEL_DOWN
#define _CODE_COUNT				FKBM_CODE_COUNT

#define _MAX_BINDINGS_PER_ACTION	FKBM_MAX_BINDINGS_PER_ACTION
#define _WHEEL_PULSE_SAMPLES		3		// a wheel notch reads as a press for this many pad samples

#define _BASE_DEGREES_PER_COUNT	0.022f	// the common "m_yaw" scale, so sensitivities carry over from other games

typedef struct {
	cchar *pszName;					// key in controls.ini
	FPadio_InputID_e nInput;		// Xbox pad input it drives
	s32 nSign;						// +1 or -1 for axes, +1 for buttons
	cchar *pszDefault;				// default bindings, comma separated
} _ActionDef_t;

// Named for what they do in Metal Arms; the pad input is the Xbox control the
// game already binds to that action.
static const _ActionDef_t _aActions[] = {
	{ "MoveForward",			FPADIO_INPUT_STICK_LEFT_Y,				+1,	"W,Up" },
	{ "MoveBack",				FPADIO_INPUT_STICK_LEFT_Y,				-1,	"S,Down" },
	{ "StrafeLeft",				FPADIO_INPUT_STICK_LEFT_X,				-1,	"A,Left" },
	{ "StrafeRight",			FPADIO_INPUT_STICK_LEFT_X,				+1,	"D,Right" },
	{ "LookUp",					FPADIO_INPUT_STICK_RIGHT_Y,				+1,	"" },
	{ "LookDown",				FPADIO_INPUT_STICK_RIGHT_Y,				-1,	"" },
	{ "TurnLeft",				FPADIO_INPUT_STICK_RIGHT_X,				-1,	"" },
	{ "TurnRight",				FPADIO_INPUT_STICK_RIGHT_X,				+1,	"" },
	{ "FirePrimary",			FPADIO_INPUT_TRIGGER_RIGHT,				+1,	"Mouse1" },
	{ "FireSecondary",			FPADIO_INPUT_TRIGGER_LEFT,				+1,	"Mouse2" },
	{ "Jump",					FPADIO_INPUT_CROSS_BOTTOM,				+1,	"Space,Enter" },
	{ "Action",					FPADIO_INPUT_CROSS_TOP,					+1,	"E" },
	{ "NextPrimaryWeapon",		FPADIO_INPUT_CROSS_RIGHT,				+1,	"Q,WheelUp,Backspace" },
	{ "NextSecondaryWeapon",	FPADIO_INPUT_CROSS_LEFT,				+1,	"G,WheelDown" },
	{ "Melee",					FPADIO_INPUT_XB_DBUTTON_STICK_RIGHT,	+1,	"V,Mouse3" },
	{ "Melee2",					FPADIO_INPUT_XB_ABUTTON_BLACK,			+1,	"F" },
	{ "WhiteButton",			FPADIO_INPUT_XB_ABUTTON_WHITE,			+1,	"C" },
	{ "LeftStickClick",			FPADIO_INPUT_XB_DBUTTON_STICK_LEFT,		+1,	"Ctrl" },
	{ "QuickSelectUp",			FPADIO_INPUT_DPAD_Y,					+1,	"1" },
	{ "QuickSelectRight",		FPADIO_INPUT_DPAD_X,					+1,	"2" },
	{ "QuickSelectDown",		FPADIO_INPUT_DPAD_Y,					-1,	"3" },
	{ "QuickSelectLeft",		FPADIO_INPUT_DPAD_X,					-1,	"4" },
	{ "Pause",					FPADIO_INPUT_START,						+1,	"Escape" },
	{ "Back",					FPADIO_INPUT_XB_DBUTTON_BACK,			+1,	"Tab" },
};
#define _ACTION_COUNT	( sizeof( _aActions ) / sizeof( _aActions[ 0 ] ) )

// Used instead while a menu calls fkbm_UseMenuBindings(). The game's menus
// treat Start like A (accept) and B as back - and B leaves the pause screen -
// so the gameplay set would make Escape confirm and the wheel go back.
static const _ActionDef_t _aMenuActions[] = {
	{ "Up",						FPADIO_INPUT_STICK_LEFT_Y,				+1,	"Up,W,WheelUp" },
	{ "Down",					FPADIO_INPUT_STICK_LEFT_Y,				-1,	"Down,S,WheelDown" },
	{ "Left",					FPADIO_INPUT_STICK_LEFT_X,				-1,	"Left,A" },
	{ "Right",					FPADIO_INPUT_STICK_LEFT_X,				+1,	"Right,D" },
	{ "Accept",					FPADIO_INPUT_CROSS_BOTTOM,				+1,	"Enter,Space" },
	{ "Back",					FPADIO_INPUT_CROSS_RIGHT,				+1,	"Escape,Backspace" },
	{ "ButtonX",				FPADIO_INPUT_CROSS_LEFT,				+1,	"X" },
	{ "ButtonY",				FPADIO_INPUT_CROSS_TOP,					+1,	"Y" },
	{ "PreviousPage",			FPADIO_INPUT_TRIGGER_LEFT,				+1,	"Q,PageUp" },
	{ "NextPage",				FPADIO_INPUT_TRIGGER_RIGHT,				+1,	"E,PageDown" },
	{ "BackButton",				FPADIO_INPUT_XB_DBUTTON_BACK,			+1,	"Tab" },
	{ "WhiteButton",			FPADIO_INPUT_XB_ABUTTON_WHITE,			+1,	"C" },
	{ "Start",					FPADIO_INPUT_START,						+1,	"" },
};
#define _MENU_ACTION_COUNT	( sizeof( _aMenuActions ) / sizeof( _aMenuActions[ 0 ] ) )

typedef struct {
	cchar *pszSection;
	const _ActionDef_t *paActions;
	u32 nActionCount;
	u32 (*paanBindings)[ _MAX_BINDINGS_PER_ACTION ];	// nActionCount entries, 0 = unbound
} _ActionSet_t;

typedef struct { cchar *pszName; u32 nCode; } _KeyName_t;

static const _KeyName_t _aKeyNames[] = {
	{ "Space", VK_SPACE }, { "Enter", VK_RETURN }, { "Escape", VK_ESCAPE }, { "Tab", VK_TAB },
	{ "Backspace", VK_BACK }, { "Shift", VK_SHIFT }, { "Ctrl", VK_CONTROL }, { "Alt", VK_MENU },
	{ "Up", VK_UP }, { "Down", VK_DOWN }, { "Left", VK_LEFT }, { "Right", VK_RIGHT },
	{ "Insert", VK_INSERT }, { "Delete", VK_DELETE }, { "Home", VK_HOME }, { "End", VK_END },
	{ "PageUp", VK_PRIOR }, { "PageDown", VK_NEXT }, { "CapsLock", VK_CAPITAL },
	{ "Numpad0", VK_NUMPAD0 }, { "Numpad1", VK_NUMPAD1 }, { "Numpad2", VK_NUMPAD2 }, { "Numpad3", VK_NUMPAD3 },
	{ "Numpad4", VK_NUMPAD4 }, { "Numpad5", VK_NUMPAD5 }, { "Numpad6", VK_NUMPAD6 }, { "Numpad7", VK_NUMPAD7 },
	{ "Numpad8", VK_NUMPAD8 }, { "Numpad9", VK_NUMPAD9 },
	{ "Minus", VK_OEM_MINUS }, { "Equals", VK_OEM_PLUS }, { "Comma", VK_OEM_COMMA }, { "Period", VK_OEM_PERIOD },
	{ "Slash", VK_OEM_2 }, { "Semicolon", VK_OEM_1 }, { "Quote", VK_OEM_7 }, { "LeftBracket", VK_OEM_4 },
	{ "RightBracket", VK_OEM_6 }, { "Backslash", VK_OEM_5 }, { "Tilde", VK_OEM_3 },
	{ "Mouse1", _CODE_MOUSE_BUTTON_1 }, { "Mouse2", _CODE_MOUSE_BUTTON_1 + 1 }, { "Mouse3", _CODE_MOUSE_BUTTON_1 + 2 },
	{ "Mouse4", _CODE_MOUSE_BUTTON_1 + 3 }, { "Mouse5", _CODE_MOUSE_BUTTON_1 + 4 },
	{ "WheelUp", _CODE_WHEEL_UP }, { "WheelDown", _CODE_WHEEL_DOWN },
};

static BOOL _bInstalled;
static u32 _aanBindings[ _ACTION_COUNT ][ _MAX_BINDINGS_PER_ACTION ];
static u32 _aanMenuBindings[ _MENU_ACTION_COUNT ][ _MAX_BINDINGS_PER_ACTION ];
static const _ActionSet_t _aSets[ 2 ] = {
	{ _INI_SECTION_BINDINGS, _aActions, _ACTION_COUNT, _aanBindings },
	{ _INI_SECTION_MENU_BINDINGS, _aMenuActions, _MENU_ACTION_COUNT, _aanMenuBindings },
};
#define _SET_GAMEPLAY	0
#define _SET_MENU		1
static f32 _fSensitivity = 2.5f;
static BOOL _bInvertMouseY = FALSE;

// Written by the raw input thread, read by the pad sampling and main threads.
static volatile BOOL8 _abCodeDown[ _CODE_COUNT ];
static volatile LONG _lWheelUpPulses, _lWheelDownPulses;
static volatile LONG _lMouseDX, _lMouseDY;
static volatile LONG _alMousePresses[ 2 ];	// left and right button presses since the last tick
static volatile LONG _lClickAcceptSamples;	// pad samples that still press A for a left click (fkbm_UseClickAsAccept)
static volatile BOOL8 _bClickAcceptNoted;
static volatile u32 _uClickAcceptNoteFrame;
#define _CLICK_ACCEPT_SAMPLES	3

// Button prompts (fkbm_IsKeyboardLastUsed): set by the raw input thread, cleared
// by the pad sampling thread. A mouse counts once it has travelled a little, so
// a bumped desk doesn't swap the prompts.
static volatile LONG _lKeyboardLastUsed = 1;
static volatile LONG _lMouseTravel;
#define _PROMPT_MOUSE_TRAVEL	40
static u32 _nBindingsGeneration;

static HANDLE _hRawThread, _hRawReady;
static HWND _hRawWnd;

// Main thread only.
static f32 _fFrameYawRads, _fFramePitchRads;
static BOOL _bCaptureRequested, _bCaptured;

// Written by the main thread, read by the pad sampling thread.
static volatile BOOL8 _bMenuNoted;
static volatile u32 _uMenuNoteFrame;		// FVid_nFrameCounter at the last fkbm_UseMenuBindings()

// Pad sampling thread only. A key held while the binding set changes is
// ignored until released if it means something else in the new set, so the
// Escape that opened the pause screen doesn't also close it.
static BOOL8 _abSuppressed[ _CODE_COUNT ];
static u32 _nSampledSet = _SET_GAMEPLAY;
static BOOL _bSampledTextEntry = FALSE;

// Text entry (fkbm_UseTextEntry): requested by the main thread, read by the pad
// sampling thread; typed characters arrive on the game window's thread, which
// is also the main thread.
static volatile BOOL8 _bTextNoted;
static volatile u32 _uTextNoteFrame;
#define _MAX_TYPED_CHARS	32
static wchar _awcTyped[ _MAX_TYPED_CHARS ];
static u32 _nTypedRead, _nTypedWrite;

static BOOL _IsOurWindowForeground( void );

// Menu pointer (fkbm_UseMenuPointer). Main thread, except the draw hook, which
// runs on the render (main) thread too.
static volatile BOOL8 _bPointerNoted;
static volatile u32 _uPointerNoteFrame;
static BOOL _bPointerValid, _bPointerMoved;
static f32 _fPointerX, _fPointerY;
static BOOL _abMenuClicked[ 2 ];
static s32 _nOSCursorShown = -1;		// -1 unknown

static BOOL _IsMenuPointerActive( void ) {
	return _bPointerNoted && ( FVid_nFrameCounter - _uPointerNoteFrame ) <= 1;
}

static BOOL _SamplePointer( f32 *pfX, f32 *pfY ) {
	HWND hWnd = FVid_bOnline ? (HWND)fwindow_GetHandle() : NULL;
	POINT oPoint;
	RECT oClient;
	if( !hWnd || !_IsOurWindowForeground() || !GetCursorPos( &oPoint ) || !ScreenToClient( hWnd, &oPoint ) ||
		!GetClientRect( hWnd, &oClient ) ) {
		return FALSE;
	}
	if( oPoint.x < 0 || oPoint.y < 0 || oPoint.x >= oClient.right || oPoint.y >= oClient.bottom ) {
		return FALSE;
	}
	return fwindow_ClientToRenderPixels( oPoint.x, oPoint.y, pfX, pfY );
}

// ftext draw hook: the pointer follows the mouse every rendered frame.
static BOOL _PointerForDraw( f32 *pfX, f32 *pfY ) {
	if( !_bInstalled || _bCaptured || !_IsMenuPointerActive() ) {
		return FALSE;
	}
	return _SamplePointer( pfX, pfY );
}

static BOOL _IsTextEntryActive( void ) {
	return _bTextNoted && ( FVid_nFrameCounter - _uTextNoteFrame ) <= 1;
}

// Keys that type something while a text field has focus.
static BOOL _IsTypingCode( u32 nCode ) {
	return ( nCode >= '0' && nCode <= '9' ) || ( nCode >= 'A' && nCode <= 'Z' ) ||
		   ( nCode >= VK_NUMPAD0 && nCode <= VK_DIVIDE ) ||
		   ( nCode >= VK_OEM_1 && nCode <= VK_OEM_3 ) || ( nCode >= VK_OEM_4 && nCode <= VK_OEM_8 ) || nCode == VK_OEM_102 ||
		   nCode == VK_SPACE || nCode == VK_BACK || nCode == VK_RETURN;
}

//-------------------------------------------------------------------------------------------------------------------

static BOOL _IsOurWindowForeground( void ) {
	HWND hWnd = GetForegroundWindow();
	DWORD dwPid = 0;
	if( !hWnd ) {
		return FALSE;
	}
	GetWindowThreadProcessId( hWnd, &dwPid );
	return dwPid == GetCurrentProcessId();
}

static void _ReleaseAll( void ) {
	for( u32 i = 0; i < _CODE_COUNT; ++i ) {
		_abCodeDown[ i ] = FALSE;
	}
	InterlockedExchange( &_lWheelUpPulses, 0 );
	InterlockedExchange( &_lWheelDownPulses, 0 );
	InterlockedExchange( &_lMouseDX, 0 );
	InterlockedExchange( &_lMouseDY, 0 );
}

static u32 _ParseKeyName( const char *pszName ) {
	if( pszName[ 0 ] && !pszName[ 1 ] ) {
		char c = pszName[ 0 ];
		if( c >= 'a' && c <= 'z' ) c = (char)( c - 'a' + 'A' );
		if( ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) ) {
			return (u32)c;
		}
	}
	if( ( pszName[ 0 ] == 'F' || pszName[ 0 ] == 'f' ) && pszName[ 1 ] >= '1' && pszName[ 1 ] <= '9' ) {
		int n = atoi( pszName + 1 );
		if( n >= 1 && n <= 12 ) {
			return VK_F1 + ( n - 1 );
		}
	}
	for( u32 i = 0; i < sizeof( _aKeyNames ) / sizeof( _aKeyNames[ 0 ] ); ++i ) {
		if( !fclib_stricmp( pszName, _aKeyNames[ i ].pszName ) ) {
			return _aKeyNames[ i ].nCode;
		}
	}
	return 0;
}

static void _ParseBindings( const _ActionSet_t *pSet, u32 nAction, const char *pszList ) {
	char szBuf[ 256 ];
	u32 nCount = 0;

	fclib_strncpy( szBuf, pszList, sizeof( szBuf ) - 1 );
	szBuf[ sizeof( szBuf ) - 1 ] = 0;

	for( u32 i = 0; i < _MAX_BINDINGS_PER_ACTION; ++i ) {
		pSet->paanBindings[ nAction ][ i ] = 0;
	}

	for( char *pszTok = strtok( szBuf, ", \t" ); pszTok && nCount < _MAX_BINDINGS_PER_ACTION; pszTok = strtok( NULL, ", \t" ) ) {
		u32 nCode = _ParseKeyName( pszTok );
		if( nCode ) {
			pSet->paanBindings[ nAction ][ nCount++ ] = nCode;
		} else {
			DEVPRINTF( "[ FKBM ] controls.ini: unknown key '%s' for [%s] %s - ignored.\n", pszTok, pSet->pszSection, pSet->paActions[ nAction ].pszName );
		}
	}
}

// Bit set of the pad inputs (and directions) nCode drives in a binding set.
static u64 _CodeOutputs( u32 nSet, u32 nCode ) {
	const _ActionSet_t *pSet = &_aSets[ nSet ];
	u64 uBits = 0;
	for( u32 i = 0; i < pSet->nActionCount; ++i ) {
		for( u32 j = 0; j < _MAX_BINDINGS_PER_ACTION; ++j ) {
			if( pSet->paanBindings[ i ][ j ] == nCode ) {
				uBits |= (u64)1 << ( ( (u32)pSet->paActions[ i ].nInput * 2 ) + ( pSet->paActions[ i ].nSign > 0 ? 1 : 0 ) );
			}
		}
	}
	return uBits;
}

static void _LoadSettings( void ) {
	char szPath[ MAX_PATH ], szValue[ 256 ];

	if( !fkbm_GetIniPath( szPath, sizeof( szPath ) ) ) {
		return;
	}

	for( u32 nSet = 0; nSet < 2; ++nSet ) {
		const _ActionSet_t *pSet = &_aSets[ nSet ];
		for( u32 i = 0; i < pSet->nActionCount; ++i ) {
			const _ActionDef_t *pAction = &pSet->paActions[ i ];
			if( GetPrivateProfileStringA( pSet->pszSection, pAction->pszName, "\x01", szValue, sizeof( szValue ), szPath ) == 1 && szValue[ 0 ] == '\x01' ) {
				// Missing: write the default so the file documents every action.
				WritePrivateProfileStringA( pSet->pszSection, pAction->pszName, pAction->pszDefault, szPath );
				fclib_strcpy( szValue, pAction->pszDefault );
			}
			_ParseBindings( pSet, i, szValue );
		}
	}

	GetPrivateProfileStringA( _INI_SECTION_MOUSE, "Sensitivity", "", szValue, sizeof( szValue ), szPath );
	if( szValue[ 0 ] ) {
		_fSensitivity = (f32)atof( szValue );
	} else {
		WritePrivateProfileStringA( _INI_SECTION_MOUSE, "Sensitivity", "2.5", szPath );
		_fSensitivity = 2.5f;
	}
	GetPrivateProfileStringA( _INI_SECTION_MOUSE, "InvertY", "", szValue, sizeof( szValue ), szPath );
	if( szValue[ 0 ] ) {
		_bInvertMouseY = atoi( szValue ) != 0;
	} else {
		WritePrivateProfileStringA( _INI_SECTION_MOUSE, "InvertY", "0", szPath );
		_bInvertMouseY = FALSE;
	}

	DEVPRINTF( "[ FKBM ] Keyboard and mouse bindings loaded from '%s' (mouse sensitivity %.2f%s).\n",
			   szPath, _fSensitivity, _bInvertMouseY ? ", inverted" : "" );
	++_nBindingsGeneration;
}

//-------------------------------------------------------------------------------------------------------------------
// Raw input thread

static void _HandleRawInput( HRAWINPUT hRawInput ) {
	RAWINPUT oRaw;
	UINT uSize = sizeof( oRaw );

	if( GetRawInputData( hRawInput, RID_INPUT, &oRaw, &uSize, sizeof( RAWINPUTHEADER ) ) == (UINT)-1 ) {
		return;
	}

	if( !_IsOurWindowForeground() ) {
		_ReleaseAll();
		return;
	}

	if( oRaw.header.dwType == RIM_TYPEMOUSE ) {
		const RAWMOUSE *pMouse = &oRaw.data.mouse;
		static const USHORT anDown[ 5 ] = { RI_MOUSE_BUTTON_1_DOWN, RI_MOUSE_BUTTON_2_DOWN, RI_MOUSE_BUTTON_3_DOWN, RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_5_DOWN };
		static const USHORT anUp[ 5 ] = { RI_MOUSE_BUTTON_1_UP, RI_MOUSE_BUTTON_2_UP, RI_MOUSE_BUTTON_3_UP, RI_MOUSE_BUTTON_4_UP, RI_MOUSE_BUTTON_5_UP };

		if( !( pMouse->usFlags & MOUSE_MOVE_ABSOLUTE ) ) {
			InterlockedExchangeAdd( &_lMouseDX, pMouse->lLastX );
			InterlockedExchangeAdd( &_lMouseDY, pMouse->lLastY );

			LONG lMove = labs( pMouse->lLastX ) + labs( pMouse->lLastY );
			if( lMove && !_lKeyboardLastUsed && InterlockedExchangeAdd( &_lMouseTravel, lMove ) + lMove >= _PROMPT_MOUSE_TRAVEL ) {
				InterlockedExchange( &_lKeyboardLastUsed, 1 );
			}
		}
		for( u32 i = 0; i < 5; ++i ) {
			if( pMouse->usButtonFlags & anDown[ i ] ) {
				InterlockedExchange( &_lKeyboardLastUsed, 1 );
				_abCodeDown[ _CODE_MOUSE_BUTTON_1 + i ] = TRUE;
				if( i < 2 ) {
					InterlockedIncrement( &_alMousePresses[ i ] );	// PC port: menu clicks
				}
				if( i == 0 && _bClickAcceptNoted && ( FVid_nFrameCounter - _uClickAcceptNoteFrame ) <= 1 ) {
					InterlockedExchange( &_lClickAcceptSamples, _CLICK_ACCEPT_SAMPLES );
				}
			}
			if( pMouse->usButtonFlags & anUp[ i ] ) _abCodeDown[ _CODE_MOUSE_BUTTON_1 + i ] = FALSE;
		}
		if( pMouse->usButtonFlags & RI_MOUSE_WHEEL ) {
			if( (SHORT)pMouse->usButtonData > 0 ) {
				InterlockedExchange( &_lWheelUpPulses, _WHEEL_PULSE_SAMPLES );
			} else if( (SHORT)pMouse->usButtonData < 0 ) {
				InterlockedExchange( &_lWheelDownPulses, _WHEEL_PULSE_SAMPLES );
			}
		}
	} else if( oRaw.header.dwType == RIM_TYPEKEYBOARD ) {
		const RAWKEYBOARD *pKey = &oRaw.data.keyboard;
		if( pKey->VKey < 255 ) {
			_abCodeDown[ pKey->VKey ] = ( pKey->Flags & RI_KEY_BREAK ) ? FALSE : TRUE;
			if( !( pKey->Flags & RI_KEY_BREAK ) ) {
				InterlockedExchange( &_lKeyboardLastUsed, 1 );
			}
		}
	}
}

static LRESULT CALLBACK _RawWndProc( HWND hWnd, UINT nMsg, WPARAM wParam, LPARAM lParam ) {
	switch( nMsg ) {
	case WM_INPUT:
		_HandleRawInput( (HRAWINPUT)lParam );
		break;
	case WM_CLOSE:
		PostQuitMessage( 0 );
		return 0;
	}
	return DefWindowProcA( hWnd, nMsg, wParam, lParam );
}

static DWORD WINAPI _RawInputThread( LPVOID ) {
	WNDCLASSA oClass;
	fang_MemZero( &oClass, sizeof( oClass ) );
	oClass.lpfnWndProc = _RawWndProc;
	oClass.hInstance = GetModuleHandleA( NULL );
	oClass.lpszClassName = "FangRawInputSink";
	RegisterClassA( &oClass );

	_hRawWnd = CreateWindowExA( 0, oClass.lpszClassName, "", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, oClass.hInstance, NULL );
	if( _hRawWnd ) {
		RAWINPUTDEVICE aDevices[ 2 ];
		aDevices[ 0 ].usUsagePage = 0x01; aDevices[ 0 ].usUsage = 0x02; aDevices[ 0 ].dwFlags = RIDEV_INPUTSINK; aDevices[ 0 ].hwndTarget = _hRawWnd;	// mouse
		aDevices[ 1 ].usUsagePage = 0x01; aDevices[ 1 ].usUsage = 0x06; aDevices[ 1 ].dwFlags = RIDEV_INPUTSINK; aDevices[ 1 ].hwndTarget = _hRawWnd;	// keyboard
		if( !RegisterRawInputDevices( aDevices, 2, sizeof( aDevices[ 0 ] ) ) ) {
			DEVPRINTF( "[ FKBM ] RegisterRawInputDevices() failed (%u).\n", GetLastError() );
		}
	} else {
		DEVPRINTF( "[ FKBM ] Could not create the raw input window (%u).\n", GetLastError() );
	}
	SetEvent( _hRawReady );

	MSG oMsg;
	while( _hRawWnd && GetMessageA( &oMsg, NULL, 0, 0 ) > 0 ) {
		DispatchMessageA( &oMsg );
	}

	if( _hRawWnd ) {
		DestroyWindow( _hRawWnd );
		_hRawWnd = NULL;
	}
	UnregisterClassA( oClass.lpszClassName, oClass.hInstance );
	return 0;
}

//-------------------------------------------------------------------------------------------------------------------

BOOL fkbm_Install( void ) {
	if( _bInstalled ) {
		return TRUE;
	}

	_ReleaseAll();
	_LoadSettings();

	_hRawReady = CreateEvent( NULL, TRUE, FALSE, NULL );
	_hRawThread = CreateThread( NULL, 0, _RawInputThread, NULL, 0, NULL );
	if( !_hRawThread ) {
		DEVPRINTF( "[ FKBM ] Could not start the raw input thread - keyboard and mouse disabled.\n" );
		CloseHandle( _hRawReady );
		return FALSE;
	}
	WaitForSingleObject( _hRawReady, 5000 );

	_fFrameYawRads = _fFramePitchRads = 0.0f;
	_bCaptureRequested = _bCaptured = FALSE;
	_nOSCursorShown = -1;
	_bPointerValid = FALSE;
	InterlockedExchange( &_alMousePresses[0], 0 );
	InterlockedExchange( &_alMousePresses[1], 0 );
	FText_pFcnGetPointer = _PointerForDraw;
	_bInstalled = TRUE;
	return TRUE;
}

void fkbm_Uninstall( void ) {
	if( !_bInstalled ) {
		return;
	}
	_bInstalled = FALSE;
	FText_pFcnGetPointer = NULL;

	if( _bCaptured ) {
		ClipCursor( NULL );
		_bCaptured = FALSE;
	}
	if( _hRawWnd ) {
		PostMessageA( _hRawWnd, WM_CLOSE, 0, 0 );
	}
	WaitForSingleObject( _hRawThread, 5000 );
	CloseHandle( _hRawThread );
	CloseHandle( _hRawReady );
	_hRawThread = NULL;
	_ReleaseAll();
}

BOOL fkbm_IsInstalled( void ) {
	return _bInstalled;
}

BOOL fkbm_SamplePad( f32 *pafInputValues ) {
	BOOL bAny = FALSE;
	u32 i, j;

	for( i = 0; i < FPADIO_MAX_INPUTS; ++i ) {
		pafInputValues[ i ] = 0.0f;
	}
	if( !_bInstalled || Fang_ConfigDefs.bPadio_IgnoreDevices ) {
		return FALSE;
	}

	BOOL bWheelUp = InterlockedDecrement( &_lWheelUpPulses ) >= 0;
	BOOL bWheelDown = InterlockedDecrement( &_lWheelDownPulses ) >= 0;
	if( !bWheelUp ) InterlockedExchange( &_lWheelUpPulses, 0 );
	if( !bWheelDown ) InterlockedExchange( &_lWheelDownPulses, 0 );

	// Menus renew their request every frame; it lapses one frame after they stop.
	u32 nSet = ( _bMenuNoted && ( FVid_nFrameCounter - _uMenuNoteFrame ) <= 1 ) ? _SET_MENU : _SET_GAMEPLAY;
	for( i = 1; i < _CODE_COUNT; ++i ) {
		if( !_abCodeDown[ i ] ) {
			_abSuppressed[ i ] = FALSE;
		} else if( nSet != _nSampledSet && i != _CODE_WHEEL_UP && i != _CODE_WHEEL_DOWN &&
				   _CodeOutputs( _nSampledSet, i ) != _CodeOutputs( nSet, i ) ) {
			_abSuppressed[ i ] = TRUE;
		}
	}
	_nSampledSet = nSet;

	// Keys held when a text field gains or loses focus are ignored until
	// released, so the Enter that confirms a name doesn't also accept the next screen.
	BOOL bTextEntry = _IsTextEntryActive();
	if( bTextEntry != _bSampledTextEntry ) {
		for( i = 1; i < _CODE_COUNT; ++i ) {
			if( _abCodeDown[ i ] && _IsTypingCode( i ) ) {
				_abSuppressed[ i ] = TRUE;
			}
		}
		_bSampledTextEntry = bTextEntry;
	}

	const _ActionSet_t *pSet = &_aSets[ nSet ];
	for( i = 0; i < pSet->nActionCount; ++i ) {
		const _ActionDef_t *pAction = &pSet->paActions[ i ];
		BOOL bDown = FALSE;
		for( j = 0; j < _MAX_BINDINGS_PER_ACTION && !bDown; ++j ) {
			u32 nCode = pSet->paanBindings[ i ][ j ];
			if( nCode == _CODE_WHEEL_UP ) {
				bDown = bWheelUp;
			} else if( nCode == _CODE_WHEEL_DOWN ) {
				bDown = bWheelDown;
			} else if( nCode && nCode < _CODE_COUNT ) {
				bDown = _abCodeDown[ nCode ] && !_abSuppressed[ nCode ] && !( bTextEntry && _IsTypingCode( nCode ) );
			}
		}
		if( bDown ) {
			f32 *pfValue = &pafInputValues[ pAction->nInput - 1 ];
			*pfValue += (f32)pAction->nSign;
			FMATH_CLAMP( *pfValue, -1.0f, 1.0f );
			bAny = TRUE;
		}
	}

	// PC port: a click on a "press A" screen
	if( InterlockedDecrement( &_lClickAcceptSamples ) >= 0 ) {
		pafInputValues[ FPADIO_INPUT_CROSS_BOTTOM - 1 ] = 1.0f;
		bAny = TRUE;
	} else {
		InterlockedExchange( &_lClickAcceptSamples, 0 );
	}

	// Two movement keys at once: keep the stick inside the unit circle, as a pad would.
	for( i = 0; i < 2; ++i ) {
		f32 *pfX = &pafInputValues[ ( i ? FPADIO_INPUT_STICK_RIGHT_X : FPADIO_INPUT_STICK_LEFT_X ) - 1 ];
		f32 *pfY = &pafInputValues[ ( i ? FPADIO_INPUT_STICK_RIGHT_Y : FPADIO_INPUT_STICK_LEFT_Y ) - 1 ];
		f32 fMag2 = ( *pfX * *pfX ) + ( *pfY * *pfY );
		if( fMag2 > 1.0f ) {
			f32 fInv = fmath_InvSqrt( fMag2 );
			*pfX *= fInv;
			*pfY *= fInv;
		}
	}

	return bAny;
}

void fkbm_BeginFrame( void ) {
	LONG lDX = InterlockedExchange( &_lMouseDX, 0 );
	LONG lDY = InterlockedExchange( &_lMouseDY, 0 );

	if( !_bInstalled || Fang_ConfigDefs.bPadio_IgnoreDevices ) {
		_fFrameYawRads = _fFramePitchRads = 0.0f;
		return;
	}

	f32 fRadsPerCount = FMATH_DEG2RAD( _BASE_DEGREES_PER_COUNT ) * _fSensitivity;
	_fFrameYawRads = (f32)lDX * fRadsPerCount;
	_fFramePitchRads = (f32)lDY * fRadsPerCount * ( _bInvertMouseY ? -1.0f : 1.0f );

	// Cursor capture follows whether gameplay used mouse look last frame.
	BOOL bWant = _bCaptureRequested && _IsOurWindowForeground() && FVid_bOnline;
	_bCaptureRequested = FALSE;

	if( bWant ) {
		HWND hWnd = (HWND)fwindow_GetHandle();
		RECT oRect;
		if( hWnd && GetClientRect( hWnd, &oRect ) ) {
			POINT oTL = { oRect.left, oRect.top }, oBR = { oRect.right, oRect.bottom };
			ClientToScreen( hWnd, &oTL );
			ClientToScreen( hWnd, &oBR );
			RECT oScreen = { oTL.x, oTL.y, oBR.x, oBR.y };
			ClipCursor( &oScreen );
		}
		if( !_bCaptured ) {
			fwindow_EnableCursor( FALSE );
			_bCaptured = TRUE;
		}
	} else if( _bCaptured ) {
		ClipCursor( NULL );
		_bCaptured = FALSE;
		_nOSCursorShown = -1;
	}

	// PC port: Windows' cursor shows over a windowed game only when nothing
	// else owns the mouse - captured for gameplay or drawn by a menu.
	if( FVid_bOnline ) {
		s32 nShow = ( !_bCaptured && !_IsMenuPointerActive() && ( FVid_Mode.nFlags & FVID_MODEFLAG_WINDOWED ) ) ? 1 : 0;
		if( nShow != _nOSCursorShown ) {
			fwindow_EnableCursor( nShow );
			_nOSCursorShown = nShow;
		}
	}

	// menu pointer and clicks for this tick
	for( u32 i = 0; i < 2; ++i ) {
		_abMenuClicked[i] = ( InterlockedExchange( &_alMousePresses[i], 0 ) > 0 );
	}
	f32 fX, fY;
	BOOL bValid = _SamplePointer( &fX, &fY );
	_bPointerMoved = bValid && ( !_bPointerValid || FMATH_FABS( fX - _fPointerX ) + FMATH_FABS( fY - _fPointerY ) > 0.5f );
	_bPointerValid = bValid;
	if( bValid ) {
		_fPointerX = fX;
		_fPointerY = fY;
	}
}

void fkbm_UseClickAsAccept( void ) {
	_uClickAcceptNoteFrame = FVid_nFrameCounter;
	_bClickAcceptNoted = TRUE;
}

void fkbm_UseMenuPointer( void ) {
	_uPointerNoteFrame = FVid_nFrameCounter;
	_bPointerNoted = TRUE;
}

BOOL fkbm_GetMenuPointer( f32 *pfX, f32 *pfY ) {
	if( !_bInstalled || !_bPointerValid ) {
		return FALSE;
	}
	*pfX = _fPointerX;
	*pfY = _fPointerY;
	return TRUE;
}

BOOL fkbm_HasMenuPointerMoved( void ) {
	return _bInstalled && _bPointerMoved;
}

BOOL fkbm_WasMenuClicked( u32 nButton ) {
	return _bInstalled && nButton < 2 && _abMenuClicked[ nButton ] && _bPointerValid;
}

void fkbm_ConsumeMenuClicks( void ) {
	_abMenuClicked[ 0 ] = _abMenuClicked[ 1 ] = FALSE;
}

f32 fkbm_GetLookYawRads( void ) {
	return _fFrameYawRads;
}

f32 fkbm_GetLookPitchRads( void ) {
	return _fFramePitchRads;
}

void fkbm_RequestMouseCapture( void ) {
	_bCaptureRequested = TRUE;
}

void fkbm_UseMenuBindings( void ) {
	_uMenuNoteFrame = FVid_nFrameCounter;
	_bMenuNoted = TRUE;
}

void fkbm_UseTextEntry( void ) {
	if( !_IsTextEntryActive() ) {
		_nTypedRead = _nTypedWrite = 0;	// nothing typed before the field had focus
	}
	_uTextNoteFrame = FVid_nFrameCounter;
	_bTextNoted = TRUE;
}

void fkbm_OnWindowChar( u32 nChar ) {
	if( !_bInstalled || !_IsTextEntryActive() ) {
		return;
	}
	if( nChar < 0x20 && nChar != '\b' && nChar != '\r' ) {
		return;
	}
	u32 nNext = ( _nTypedWrite + 1 ) % _MAX_TYPED_CHARS;
	if( nNext != _nTypedRead ) {
		_awcTyped[ _nTypedWrite ] = (wchar)nChar;
		_nTypedWrite = nNext;
	}
}

wchar fkbm_ReadTypedChar( void ) {
	if( _nTypedRead == _nTypedWrite ) {
		return 0;
	}
	wchar wc = _awcTyped[ _nTypedRead ];
	_nTypedRead = ( _nTypedRead + 1 ) % _MAX_TYPED_CHARS;
	return wc;
}

//-------------------------------------------------------------------------------------------------------------------
// Binding table queries (see fkbm.h)

u32 fkbm_GetActionCount( BOOL bMenuSet ) {
	return _aSets[ bMenuSet ? _SET_MENU : _SET_GAMEPLAY ].nActionCount;
}

cchar *fkbm_GetActionName( BOOL bMenuSet, u32 nAction ) {
	const _ActionSet_t *pSet = &_aSets[ bMenuSet ? _SET_MENU : _SET_GAMEPLAY ];
	return ( nAction < pSet->nActionCount ) ? pSet->paActions[ nAction ].pszName : NULL;
}

cchar *fkbm_GetActionDefault( BOOL bMenuSet, u32 nAction ) {
	const _ActionSet_t *pSet = &_aSets[ bMenuSet ? _SET_MENU : _SET_GAMEPLAY ];
	return ( nAction < pSet->nActionCount ) ? pSet->paActions[ nAction ].pszDefault : NULL;
}

cchar *fkbm_GetCodeName( u32 nCode ) {
	// Letters and digits are their own names; F1-F12 are built.
	static const char *const _apszSingle[ 36 ] = {
		"A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P","Q","R","S","T","U","V","W","X","Y","Z",
		"0","1","2","3","4","5","6","7","8","9",
	};
	static const char *const _apszF[ 12 ] = { "F1","F2","F3","F4","F5","F6","F7","F8","F9","F10","F11","F12" };

	if( nCode >= 'A' && nCode <= 'Z' ) {
		return _apszSingle[ nCode - 'A' ];
	}
	if( nCode >= '0' && nCode <= '9' ) {
		return _apszSingle[ 26 + ( nCode - '0' ) ];
	}
	if( nCode >= VK_F1 && nCode <= VK_F12 ) {
		return _apszF[ nCode - VK_F1 ];
	}
	for( u32 i = 0; i < sizeof( _aKeyNames ) / sizeof( _aKeyNames[ 0 ] ); ++i ) {
		if( _aKeyNames[ i ].nCode == nCode ) {
			return _aKeyNames[ i ].pszName;
		}
	}
	return NULL;
}

//-------------------------------------------------------------------------------------------------------------------
// Button prompts (see fkbm.h)

BOOL fkbm_IsKeyboardLastUsed( void ) {
	return _bInstalled && _lKeyboardLastUsed;
}

void fkbm_NoteGamepadInput( void ) {
	InterlockedExchange( &_lKeyboardLastUsed, 0 );
	InterlockedExchange( &_lMouseTravel, 0 );
}

u32 fkbm_GetBindingsGeneration( void ) {
	return _nBindingsGeneration;
}

// The first code bound to nPadInput (positive) in a set; with nAlsoInSet a
// valid set, only a code that drives the same input there too.
static u32 _PromptCode( u32 nSet, u32 nPadInput, u32 nAlsoInSet ) {
	const _ActionSet_t *pSet = &_aSets[ nSet ];
	u64 uBit = (u64)1 << ( ( nPadInput * 2 ) + 1 );
	for( u32 i = 0; i < pSet->nActionCount; ++i ) {
		if( (u32)pSet->paActions[ i ].nInput != nPadInput || pSet->paActions[ i ].nSign <= 0 ) {
			continue;
		}
		for( u32 j = 0; j < _MAX_BINDINGS_PER_ACTION; ++j ) {
			u32 nCode = pSet->paanBindings[ i ][ j ];
			if( nCode && ( nAlsoInSet > _SET_MENU || ( _CodeOutputs( nAlsoInSet, nCode ) & uBit ) ) ) {
				return nCode;
			}
		}
	}
	return 0;
}

cwchar *fkbm_GetPromptKeyName( u32 nPadInput, u32 nSets ) {
	static const struct { cchar *pszName; cwchar *pwszPrompt; } _aPromptNames[] = {
		{ "Mouse1", L"Left Mouse" }, { "Mouse2", L"Right Mouse" }, { "Mouse3", L"Middle Mouse" },
		{ "Mouse4", L"Mouse 4" }, { "Mouse5", L"Mouse 5" }, { "WheelUp", L"Wheel Up" }, { "WheelDown", L"Wheel Down" },
		{ "Escape", L"Esc" }, { "PageUp", L"Page Up" }, { "PageDown", L"Page Down" }, { "CapsLock", L"Caps Lock" },
		{ "Minus", L"-" }, { "Equals", L"=" }, { "Comma", L"," }, { "Period", L"." }, { "Slash", L"/" },
		{ "Semicolon", L";" }, { "Quote", L"'" }, { "LeftBracket", L"[" }, { "RightBracket", L"]" }, { "Backslash", L"\\" },
	};
	#define __MAX_PROMPT_NAME	16
	static wchar _aawcNames[ _CODE_COUNT ][ __MAX_PROMPT_NAME ];

	u32 nCode = 0;
	if( nPadInput >= FPADIO_MAX_INPUTS + 1 ) {
		return NULL;
	}
	if( nSets == FKBM_PROMPT_BOTH ) {
		nCode = _PromptCode( _SET_GAMEPLAY, nPadInput, _SET_MENU );
	}
	if( !nCode && ( nSets & FKBM_PROMPT_GAMEPLAY ) ) {
		nCode = _PromptCode( _SET_GAMEPLAY, nPadInput, (u32)-1 );
	}
	if( !nCode && ( nSets & FKBM_PROMPT_MENU ) ) {
		nCode = _PromptCode( _SET_MENU, nPadInput, (u32)-1 );
	}
	cchar *pszName = nCode ? fkbm_GetCodeName( nCode ) : NULL;
	if( !pszName ) {
		return NULL;
	}

	wchar *pwszName = _aawcNames[ nCode ];
	if( !pwszName[ 0 ] ) {
		u32 i;
		for( i = 0; i < sizeof( _aPromptNames ) / sizeof( _aPromptNames[ 0 ] ); ++i ) {
			if( !fclib_stricmp( pszName, _aPromptNames[ i ].pszName ) ) {
				fclib_wcsncpy( pwszName, _aPromptNames[ i ].pwszPrompt, __MAX_PROMPT_NAME - 1 );
				break;
			}
		}
		if( i == sizeof( _aPromptNames ) / sizeof( _aPromptNames[ 0 ] ) ) {
			// "Numpad4" -> "Num 4"; anything else as controls.ini spells it
			if( !strncmp( pszName, "Numpad", 6 ) ) {
				_snwprintf( pwszName, __MAX_PROMPT_NAME - 1, L"Num %hs", pszName + 6 );
			} else {
				_snwprintf( pwszName, __MAX_PROMPT_NAME - 1, L"%hs", pszName );
			}
		}
		pwszName[ __MAX_PROMPT_NAME - 1 ] = 0;
	}
	return pwszName;
	#undef __MAX_PROMPT_NAME
}

u32 fkbm_ParseCodeName( cchar *pszName ) {
	return ( pszName && pszName[ 0 ] ) ? _ParseKeyName( pszName ) : 0;
}

BOOL fkbm_GetIniPath( char *pszPath, u32 nPathSize ) {
	char szPath[ MAX_PATH ];

	GetModuleFileNameA( NULL, szPath, sizeof( szPath ) );
	char *pszSlash = strrchr( szPath, '\\' );
	if( pszSlash ) {
		pszSlash[ 1 ] = 0;
	} else {
		szPath[ 0 ] = 0;
	}
	if( fclib_strlen( szPath ) + sizeof( _INI_FILENAME ) > nPathSize ) {
		return FALSE;
	}
	fclib_strcpy( pszPath, szPath );
	fclib_strcat( pszPath, _INI_FILENAME );
	return TRUE;
}
