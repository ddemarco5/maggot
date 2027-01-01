//////////////////////////////////////////////////////////////////////////////////////
// rendertest.cpp - Draws fixed scenes with the engine, and saves a picture of each.
//
// The scenes (scenes.cpp) only use the engine's own drawing functions, so the same ones can
// be drawn by any renderer. port/picdiff compares the pictures.
//
// Usage: rendertest <folder> [data=PATH] [scene=NAME] [anisotropy=N]
//
//   data=PATH   The retail data. Without it, mettlearms_xb.mst in ../../assets from the
//               program, like the game. If it isn't there, the scenes that need it are skipped.
//   scene=NAME  Draw only this one.
//   anisotropy=N  Anisotropic filtering, from 1 (none) to 16.
//
// The result is 0 if all scenes are drawn and saved, or skipped, and 1 if not.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "scenes.h"

#include "ffile.h"
#include "fmath.h"
#include "frenderback.h"
#include "fres.h"
#include "ftex.h"
#include "ftext.h"
#include "fvid.h"
#include "fviewport.h"
#include "ScreenGrab.h"

#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define _WIDTH				1280
#define _HEIGHT				720

// Some things are only there after a frame or two, such as what was drawn to a texture.
#define _FRAMES_PER_SCENE	4


static FILE *_pLogFile;

static void _Log( cchar *pszFormat, FANG_VA_LIST Args ) {
	if( _pLogFile ) {
		vfprintf( _pLogFile, pszFormat, Args );
		fflush( _pLogFile );
	}
}


static BOOL _Fail( cchar *pszProblem ) {
	fprintf( stderr, "rendertest: %s See rendertest.log in the folder.\n", pszProblem );
	return FALSE;
}


static BOOL _FileExists( cchar *pszPath ) {
	FILE *pFile = fopen( pszPath, "rb" );
	if( pFile ) {
		fclose( pFile );
	}
	return pFile != NULL;
}


// pszMasterFile can be empty.
static BOOL _StartEngine( char *pszMasterFile, u32 nAnisotropy ) {
	if( cchar *pszProblem = frenderback_GetProblem() ) {
		return _Fail( pszProblem );
	}
	fang_Init();
	Fang_ConfigDefs.nRes_HeapBytes = 64 * 1024 * 1024;
	Fang_ConfigDefs.pszFile_MasterFilePathName = pszMasterFile[0] ? pszMasterFile : NULL;
	Fang_ConfigDefs.pFang_FcnPrintf = _Log;
	Fang_ConfigDefs.bPadio_IgnoreDevices = TRUE;
	Fang_ConfigDefs.nTex_MaxAnisotropy = nAnisotropy;
	if( !fang_Startup() ) {
		return _Fail( "The engine doesn't start." );
	}

	// A window of exactly this size, with the most depth and stencil bits
	const FVidMode_t *pBest = NULL;
	fvid_Enumerate( FVID_RENDERER_HARDWARE );
	if( fvid_GetDeviceCount() == 0 ) {
		return _Fail( "There is no graphics card that the renderer can use." );
	}
	for( u32 i = 0; i < fvid_GetModeCount( 0 ); i++ ) {
		const FVidMode_t *pMode = fvid_GetModeInfo( 0, i );
		if( ( pMode->nFlags & FVID_MODEFLAG_WINDOWED ) && pMode->nPixelsAcross == _WIDTH && pMode->nPixelsDown == _HEIGHT ) {
			if( !pBest || pMode->nColorBits + pMode->nDepthBits + pMode->nStencilBits > pBest->nColorBits + pBest->nDepthBits + pBest->nStencilBits ) {
				pBest = pMode;
			}
		}
	}
	if( !pBest ) {
		return _Fail( "The renderer has no window of 1280x720." );
	}

	FVidWin_t Win;
	fang_MemZero( &Win, sizeof( Win ) );
	Win.VidDev = *fvid_GetDeviceInfo( 0 );
	Win.VidMode = *pBest;
	Win.hInstance = GetModuleHandle( NULL );
	strcpy( Win.szWindowTitle, "rendertest" );
	if( !fvid_CreateWindow( &Win ) ) {
		return _Fail( "The window can't be made." );
	}
	if( FVid_Mode.nPixelsAcross != _WIDTH || FVid_Mode.nPixelsDown != _HEIGHT ) {
		return _Fail( "The window has the wrong size." );
	}
	if( ftext_Install() == FTEXT_ERROR ) {
		return _Fail( "The text system doesn't start." );
	}
	return TRUE;
}


static void _HandleMessages( void ) {
	MSG Message;
	while( PeekMessage( &Message, NULL, 0, 0, PM_REMOVE ) ) {
		TranslateMessage( &Message );
		DispatchMessage( &Message );
	}
}


static BOOL _DrawScene( const Scene_t *pScene, cchar *pszFolder ) {
	const FResFrame_t ResFrame = fres_GetFrame();
	BOOL bOK = !pScene->pFcnLoad || pScene->pFcnLoad();

	for( u32 i = 0; bOK && i < _FRAMES_PER_SCENE; i++ ) {
		_HandleMessages();
		fvid_Begin();
		fviewport_SetActive( NULL );
		fviewport_Clear( FVIEWPORT_CLEARFLAG_ALL, 0.0f, 0.0f, 0.0f, 1.0f, 0 );
		pScene->pFcnDraw();
		fviewport_SetActive( NULL );
		fvid_End();

		if( i == _FRAMES_PER_SCENE - 1 ) {
			char szPath[256];
			sprintf( szPath, "%s\\%s.tga", pszFolder, pScene->pszName );
			bOK = screengrab_SaveTga( szPath );
		}
		bOK = fvid_Swap() && bOK;
	}

	ftex_ClearRenderTargets();
	fres_ReleaseFrame( ResFrame );
	return bOK;
}


int main( int nArgs, char **apszArgs ) {
	cchar *pszFolder = NULL;
	cchar *pszOnlyScene = NULL;
	u32 nAnisotropy = 1;
	static char szMasterFile[MAX_PATH];
	char szPath[256];
	BOOL bDataGiven = FALSE;
	BOOL bArgsOK = TRUE;

	for( s32 i = 1; i < nArgs; i++ ) {
		if( strncmp( apszArgs[i], "data=", 5 ) == 0 && strlen( apszArgs[i] + 5 ) < sizeof( szMasterFile ) ) {
			strcpy( szMasterFile, apszArgs[i] + 5 );
			bDataGiven = TRUE;
		} else if( strncmp( apszArgs[i], "scene=", 6 ) == 0 ) {
			pszOnlyScene = apszArgs[i] + 6;
		} else if( strncmp( apszArgs[i], "anisotropy=", 11 ) == 0 ) {
			nAnisotropy = (u32)atoi( apszArgs[i] + 11 );
		} else if( !pszFolder && strlen( apszArgs[i] ) < 200 ) {
			pszFolder = apszArgs[i];
		} else {
			bArgsOK = FALSE;
		}
	}
	if( !pszFolder || !bArgsOK ) {
		fprintf( stderr, "Usage: rendertest <folder> [data=PATH] [scene=NAME] [anisotropy=1..16]\n" );
		return 1;
	}

	if( !bDataGiven ) {
		GetModuleFileNameA( NULL, szMasterFile, sizeof( szMasterFile ) - 40 );
		char *pszEnd = strrchr( szMasterFile, '\\' );
		strcpy( pszEnd ? pszEnd + 1 : szMasterFile, "..\\..\\assets\\mettlearms_xb.mst" );
	}
	if( !_FileExists( szMasterFile ) ) {
		if( bDataGiven ) {
			fprintf( stderr, "rendertest: There is no '%s'.\n", szMasterFile );
			return 1;
		}
		szMasterFile[0] = 0;
	}

	_mkdir( pszFolder );
	sprintf( szPath, "%s\\rendertest.log", pszFolder );
	_pLogFile = fopen( szPath, "wt" );
	if( !_pLogFile ) {
		fprintf( stderr, "rendertest: Can't write to '%s'.\n", pszFolder );
		return 1;
	}

	if( !_StartEngine( szMasterFile, nAnisotropy ) ) {
		return 1;
	}
	if( !screengrab_Init( pszFolder ) || !scenes_Init() ) {
		_Fail( "Can't get ready for the scenes." );
		return 1;
	}

	setvbuf( stdout, NULL, _IONBF, 0 );		// A crash would lose the names of the scenes before it
	u32 nDrawn = 0;
	BOOL bAllOK = TRUE;
	for( u32 i = 0; i < Scenes_nCount; i++ ) {
		const Scene_t *pScene = &Scenes_aScenes[i];
		if( pszOnlyScene && strcmp( pszOnlyScene, pScene->pszName ) != 0 ) {
			continue;
		}
		if( pScene->bNeedsRetailData && !szMasterFile[0] ) {
			printf( "%-16s skipped, there is no retail data\n", pScene->pszName );
			continue;
		}
		const BOOL bOK = _DrawScene( pScene, pszFolder );
		printf( "%-16s %s\n", pScene->pszName, bOK ? "saved" : "FAILED" );
		nDrawn++;
		bAllOK = bAllOK && bOK;
	}
	if( nDrawn == 0 ) {
		fprintf( stderr, "rendertest: No scene was drawn.\n" );
		bAllOK = FALSE;
	}

	screengrab_Shutdown();
	ftext_Uninstall();
	fvid_DestroyWindow();
	fang_Shutdown();
	fclose( _pLogFile );
	_pLogFile = NULL;
	return bAllOK ? 0 : 1;
}
