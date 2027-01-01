//////////////////////////////////////////////////////////////////////////////////////
// rendererswitch.cpp - Starts the game's other program, if that one has the renderer to use.
//
// The other program gets the same command line and reads the same settings. So it comes to the same
// answer, and doesn't start this one again.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "rendererswitch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "frenderback.h"


typedef struct {
	cchar *pszRenderer;			// What frenderback_GetName returns
	cchar *pszProgram;
} Program_t;

// The first one is the default.
static const Program_t _aPrograms[] = {
	{ "dx9",	"ma_win_dx9.exe" },
	{ "vulkan",	"ma_win.exe" },
};
#define _PROGRAM_COUNT		( sizeof( _aPrograms ) / sizeof( _aPrograms[0] ) )


static const Program_t *_FindProgram( cchar *pszRenderer ) {
	for( u32 i = 0; i < _PROGRAM_COUNT; i++ ) {
		if( _stricmp( pszRenderer, _aPrograms[i].pszRenderer ) == 0 ) {
			return &_aPrograms[i];
		}
	}
	return NULL;
}


// Like "play", these can have a - or / in front.
static const Program_t *_FindProgramOfArgument( cchar *pszArgument ) {
	return _FindProgram( pszArgument + strspn( pszArgument, "-/" ) );
}


// Another file in the folder of this program
static void _GetPath( cchar *pszFile, char *pszPath ) {
	GetModuleFileNameA( NULL, pszPath, MAX_PATH );
	char *pszSlash = strrchr( pszPath, '\\' );
	char *pszName = pszSlash ? pszSlash + 1 : pszPath;
	_snprintf( pszName, MAX_PATH - ( pszName - pszPath ), "%s", pszFile );
	pszPath[MAX_PATH - 1] = 0;
}


static const Program_t *_GetWantedProgram( void ) {
	for( int i = 1; i < __argc; i++ ) {
		const Program_t *pProgram = _FindProgramOfArgument( __argv[i] );
		if( pProgram ) {
			return pProgram;
		}
	}

	char szIniPath[MAX_PATH], szRenderer[32];
	_GetPath( "ma_win.ini", szIniPath );
	GetPrivateProfileStringA( "VIDEO", "RENDERER", "", szRenderer, sizeof( szRenderer ), szIniPath );
	const Program_t *pProgram = _FindProgram( szRenderer );
	return pProgram ? pProgram : &_aPrograms[0];
}


BOOL rendererswitch_IsRenderer( cchar *pszArgument ) {
	return _FindProgramOfArgument( pszArgument ) != NULL;
}


BOOL rendererswitch_StartOther( cchar *pszCommandLine, BOOL bWait, int *pnExitCode ) {
	const Program_t *pWanted = _GetWantedProgram();
	if( pWanted == _FindProgram( frenderback_GetName() ) ) {
		return FALSE;
	}

	char szThis[MAX_PATH], szOther[MAX_PATH];
	GetModuleFileNameA( NULL, szThis, sizeof( szThis ) );
	_GetPath( pWanted->pszProgram, szOther );

	// If someone gave this program the other one's name, it would start itself forever.
	BOOL bStarted = FALSE;
	PROCESS_INFORMATION Process;
	if( _stricmp( szThis, szOther ) != 0 ) {
		const size_t nBytes = strlen( szOther ) + strlen( pszCommandLine ) + 4;
		char *pszFullLine = (char *)malloc( nBytes );		// Windows may change it
		if( pszFullLine ) {
			_snprintf( pszFullLine, nBytes, "\"%s\" %s", szOther, pszCommandLine );
			STARTUPINFOA Startup;
			memset( &Startup, 0, sizeof( Startup ) );
			Startup.cb = sizeof( Startup );
			bStarted = CreateProcessA( szOther, pszFullLine, NULL, NULL, FALSE, 0, NULL, NULL, &Startup, &Process );
			free( pszFullLine );
		}
	}

	*pnExitCode = 1;
	if( !bStarted ) {
		char szText[MAX_PATH + 300];
		_snprintf( szText, sizeof( szText ), "The game can't start %s, the program that draws with \"%s\". It belongs beside this one.\n\n"
				   "To use another renderer, change RENDERER under [VIDEO] in ma_win.ini. It can be dx9 or vulkan.", pWanted->pszProgram, pWanted->pszRenderer );
		szText[sizeof( szText ) - 1] = 0;
		MessageBoxA( NULL, szText, "Graphics", MB_OK | MB_ICONSTOP | MB_SETFOREGROUND );
		return TRUE;
	}

	if( bWait ) {
		DWORD nExitCode;
		WaitForSingleObject( Process.hProcess, INFINITE );
		if( GetExitCodeProcess( Process.hProcess, &nExitCode ) ) {
			*pnExitCode = (int)nExitCode;
		}
	} else {
		*pnExitCode = 0;
	}
	CloseHandle( Process.hThread );
	CloseHandle( Process.hProcess );
	return TRUE;
}
