//////////////////////////////////////////////////////////////////////////////////////
// fwindow_win.cpp - Canine's game window, for Windows.
//
// Keys and mouse buttons aren't read here. fdx8kbm.cpp does that, and only gets typed text
// from this window.
//////////////////////////////////////////////////////////////////////////////////////

#include "fwindow.h"

#include <atomic>

#include <windows.h>

#include "fkbm.h"
#include "floop.h"


namespace {

constexpr char _CLASS_NAME[] = "Canine window";

HWND _hWnd;
HINSTANCE _hInstance;
FWindowKind_e _nKind;
bool _bCursorOn;
bool _bHasPicture;
FWindowPicture_t _Picture;

// Other threads may ask for these.
std::atomic<bool> _bMinimized, _bHaveFocus, _bClosed;


// Keeps the monitor on, and the screen saver off, while the game has the focus. Someone with a
// controller may not touch the keyboard or mouse for hours.
void _KeepAwake( bool bAwake ) {
	SetThreadExecutionState( bAwake ? ( ES_CONTINUOUS | ES_DISPLAY_REQUIRED ) : ES_CONTINUOUS );
}

void _ShowCursor( void ) {
	SetCursor( ( _bCursorOn && _nKind != FWINDOW_KIND_FULLSCREEN ) ? LoadCursor( nullptr, IDC_ARROW ) : nullptr );
}

LRESULT CALLBACK _WindowProc( HWND hWnd, UINT nMessage, WPARAM wParam, LPARAM lParam ) {
	switch( nMessage ) {
	case WM_CHAR:
		fkbm_OnWindowChar( (u32)wParam );
		break;

	case WM_SETFOCUS:
		_bHaveFocus = true;
		_KeepAwake( true );
		break;

	case WM_KILLFOCUS:
		_bHaveFocus = false;
		_KeepAwake( false );
		break;

	// Also when another window becomes the active one: the game doesn't draw then.
	case WM_NCACTIVATE:
		_bMinimized = !wParam;
		break;

	case WM_SIZE:
		_bMinimized = ( wParam == SIZE_MINIMIZED );
		break;

	case WM_SETCURSOR:
		// Windows itself puts the arrow back.
		if( !_bCursorOn || _nKind == FWINDOW_KIND_FULLSCREEN ) {
			SetCursor( nullptr );
			return TRUE;
		}
		break;

	case WM_NCHITTEST:
		if( _nKind == FWINDOW_KIND_FULLSCREEN ) {
			return HTCLIENT;
		}
		break;

	case WM_SYSCOMMAND:
		// Windows uses the low four bits for itself.
		switch( wParam & 0xfff0 ) {
		case SC_SCREENSAVE:
		case SC_MONITORPOWER:
			if( _bHaveFocus ) {
				return 0;
			}
			break;

		case SC_MOVE:
		case SC_SIZE:
		case SC_MAXIMIZE:
		case SC_KEYMENU:		// Alt opens the window's menu, and the game would stop until it closes.
			if( _nKind == FWINDOW_KIND_FULLSCREEN ) {
				return 0;
			}
			break;
		}
		break;

	case WM_CLOSE:
		// The game asks for this, and ends by itself. It can't ask while it is paused.
		_bClosed = true;
		floop_PauseGameloop( FALSE );
		return 0;
	}
	return DefWindowProcA( hWnd, nMessage, wParam, lParam );
}

}	// namespace


BOOL fwindow_Create( const FWindowDesc_t *pDesc ) {
	FASSERT( !_hWnd );

	_nKind = pDesc->nKind;
	_hInstance = (HINSTANCE)pDesc->hInstance;
	_bCursorOn = ( _nKind != FWINDOW_KIND_FULLSCREEN );
	_bHasPicture = false;
	_bMinimized = _bHaveFocus = _bClosed = false;

	HICON hIcon = pDesc->nIconID ? LoadIconA( _hInstance, MAKEINTRESOURCEA( pDesc->nIconID ) ) : nullptr;
	WNDCLASSA Class = {};
	Class.lpfnWndProc = _WindowProc;
	Class.hInstance = _hInstance;
	Class.hIcon = hIcon ? hIcon : LoadIcon( nullptr, IDI_APPLICATION );
	Class.hCursor = LoadCursor( nullptr, IDC_ARROW );
	Class.hbrBackground = (HBRUSH)GetStockObject( BLACK_BRUSH );
	Class.lpszClassName = _CLASS_NAME;
	if( !RegisterClassA( &Class ) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS ) {
		DEVPRINTF( "[ FWINDOW ] Error %u: Could not register the window's class.\n", GetLastError() );
		return FALSE;
	}

	DWORD nStyle = WS_POPUP | WS_VISIBLE;
	RECT Place = { 0, 0, (LONG)pDesc->nWidth, (LONG)pDesc->nHeight };
	POINT Corner = { 0, 0 };
	if( _nKind == FWINDOW_KIND_WINDOWED ) {
		nStyle |= WS_CAPTION | WS_MINIMIZEBOX | WS_SYSMENU;
		AdjustWindowRect( &Place, nStyle, FALSE );
	} else {
		MONITORINFO Monitor = {};
		Monitor.cbSize = sizeof( Monitor );
		if( GetMonitorInfoA( (HMONITOR)pDesc->hMonitor, &Monitor ) ) {
			Corner = { Monitor.rcMonitor.left, Monitor.rcMonitor.top };
			if( _nKind == FWINDOW_KIND_BORDERLESS ) {
				Place = Monitor.rcMonitor;
			}
		}
	}

	_hWnd = CreateWindowExA( 0, _CLASS_NAME, pDesc->pszTitle, nStyle, Corner.x, Corner.y, Place.right - Place.left,
							 Place.bottom - Place.top, nullptr, nullptr, _hInstance, nullptr );
	if( !_hWnd ) {
		DEVPRINTF( "[ FWINDOW ] Error %u: Could not make the window.\n", GetLastError() );
		UnregisterClassA( _CLASS_NAME, _hInstance );
		return FALSE;
	}

	// If the game is started behind other windows, it draws until it has been in front once.
	_bMinimized = false;

	u32 nWidth, nHeight;
	fwindow_GetSize( &nWidth, &nHeight );
	static constexpr const char *_KIND_NAMES[] = { "Window", "Borderless window", "Full screen window" };
	DEVPRINTF( "[ FWINDOW ] %s of %ux%u at %d,%d.\n", _KIND_NAMES[_nKind], nWidth, nHeight, Corner.x, Corner.y );
	return TRUE;
}

void fwindow_Destroy( void ) {
	if( !_hWnd ) {
		return;
	}
	DestroyWindow( _hWnd );
	UnregisterClassA( _CLASS_NAME, _hInstance );
	_hWnd = nullptr;
	_KeepAwake( false );
	_bHasPicture = false;
	_bMinimized = _bHaveFocus = _bClosed = false;
}

void fwindow_GetSize( u32 *pnWidth, u32 *pnHeight ) {
	RECT Client = {};
	if( _hWnd ) {
		GetClientRect( _hWnd, &Client );
	}
	*pnWidth = (u32)Client.right;
	*pnHeight = (u32)Client.bottom;
}

void fwindow_SetPicture( const FWindowPicture_t *pPicture ) {
	_Picture = *pPicture;
	_bHasPicture = true;
}

void *fwindow_GetHandle( void ) {
	return _hWnd;
}

BOOL fwindow_IsMinimized( void ) {
	return _bMinimized;
}

BOOL fwindow_HaveFocus( void ) {
	return _bHaveFocus && !_bMinimized;
}

BOOL fwindow_WasClosed( void ) {
	return _bClosed;
}

void fwindow_EnableCursor( BOOL bEnable ) {
	_bCursorOn = ( bEnable != FALSE );
	if( _hWnd ) {
		_ShowCursor();
	}
}

BOOL fwindow_ClientToRenderPixels( s32 nClientX, s32 nClientY, f32 *pfX, f32 *pfY ) {
	u32 nWidth, nHeight;
	fwindow_GetSize( &nWidth, &nHeight );
	if( !_bHasPicture || !nWidth || !nHeight || !_Picture.nWidth || !_Picture.nHeight ) {
		return FALSE;
	}

	const f32 fBackX = (f32)nClientX * (f32)_Picture.nBackWidth / (f32)nWidth;
	const f32 fBackY = (f32)nClientY * (f32)_Picture.nBackHeight / (f32)nHeight;
	*pfX = ( fBackX - (f32)_Picture.nLeft ) * (f32)_Picture.nRenderWidth / (f32)_Picture.nWidth;
	*pfY = ( fBackY - (f32)_Picture.nTop ) * (f32)_Picture.nRenderHeight / (f32)_Picture.nHeight;
	return TRUE;
}
