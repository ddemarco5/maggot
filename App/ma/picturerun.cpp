//////////////////////////////////////////////////////////////////////////////////////
// picturerun.cpp - PC port: plays a level the same way each time, and saves pictures of it.
//
// See picturerun.h.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "picturerun.h"
#include "rendererswitch.h"

#if FANG_PLATFORM_WIN

#include "CamManual.h"
#include "fclib.h"
#include "fmath.h"
#include "fperf.h"
#include "fvid.h"
#include "game.h"
#include "gamecam.h"
#include "gameloop.h"
#include "win/ScreenGrab.h"

#include <direct.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define _RANDOM_SEED			5489
#define _MAX_PICTURES			64
#define _MAX_FRAME				( 60 * 60 * 30 )	// Half an hour

static BOOL _bActive;
static char _szWorldName[32];
static char _szFolder[200];
static u32 _anPictureFrames[_MAX_PICTURES] = { 60, 300, 600 };	// In ascending order
static u32 _nPictureCount = 3;

static BOOL _bHoldCamera;
static f32 _afCamera[5];			// Position, then yaw and pitch in degrees
static CFMtx43A _CameraMtx;
static CCamManualInfo _CameraInfo;

static BOOL _bInLevel;				// The level has started
static u32 _nFrame;					// Of the level, from 1
static u32 _nNextPicture;
static FILE *_pListFile;


static BOOL _ReadFrames( cchar *pszText ) {
	_nPictureCount = 0;

	while( TRUE ) {
		char *pszEnd;
		const unsigned long nFrame = strtoul( pszText, &pszEnd, 10 );
		if( pszEnd == pszText || nFrame == 0 || nFrame > _MAX_FRAME || _nPictureCount >= _MAX_PICTURES ) {
			return FALSE;
		}
		if( _nPictureCount && nFrame <= _anPictureFrames[_nPictureCount - 1] ) {
			return FALSE;
		}
		_anPictureFrames[_nPictureCount++] = (u32)nFrame;

		if( *pszEnd == 0 ) {
			return TRUE;
		}
		if( *pszEnd != ',' ) {
			return FALSE;
		}
		pszText = pszEnd + 1;
	}
}


static BOOL _ReadCamera( cchar *pszText ) {
	char cRest;
	return sscanf( pszText, "%f,%f,%f,%f,%f%c", &_afCamera[0], &_afCamera[1], &_afCamera[2], &_afCamera[3], &_afCamera[4], &cRest ) == 5;
}


// The value if pszArg is pszName=value, or NULL.
static cchar *_GetValue( cchar *pszArg, cchar *pszName ) {
	const size_t nLength = strlen( pszName );
	return ( _strnicmp( pszArg, pszName, nLength ) == 0 && pszArg[nLength] == '=' ) ? &pszArg[nLength + 1] : NULL;
}


static BOOL _CopyText( char *pszDest, u32 nDestBytes, cchar *pszText ) {
	if( !pszText[0] || strlen( pszText ) >= nDestBytes ) {
		return FALSE;
	}
	strcpy( pszDest, pszText );
	return TRUE;
}


BOOL picturerun_ReadCommandLine( s32 nArgs, char **apszArgs, cchar **ppszProblem ) {
	s32 i;
	cchar *pszValue;

	*ppszProblem = NULL;

	for( i = 1; i < nArgs; i++ ) {
		if( _stricmp( apszArgs[i], "pictures" ) == 0 ) {
			_bActive = TRUE;
		}
	}
	if( !_bActive ) {
		return TRUE;
	}

	for( i = 1; i < nArgs; i++ ) {
		if( ( pszValue = _GetValue( apszArgs[i], "world" ) ) ) {
			if( !_CopyText( _szWorldName, sizeof( _szWorldName ), pszValue ) ) {
				*ppszProblem = "world= needs the name of a world file, such as world=wedmmines01.";
			}
		} else if( ( pszValue = _GetValue( apszArgs[i], "folder" ) ) ) {
			if( !_CopyText( _szFolder, sizeof( _szFolder ), pszValue ) ) {
				*ppszProblem = "folder= needs the path of a folder, of less than 200 characters.";
			}
		} else if( ( pszValue = _GetValue( apszArgs[i], "frames" ) ) ) {
			if( !_ReadFrames( pszValue ) ) {
				*ppszProblem = "frames= needs up to 64 numbers in ascending order, such as frames=60,300,600.";
			}
		} else if( ( pszValue = _GetValue( apszArgs[i], "camera" ) ) ) {
			_bHoldCamera = TRUE;
			if( !_ReadCamera( pszValue ) ) {
				*ppszProblem = "camera= needs five numbers: X,Y,Z,YAW,PITCH.";
			}
		} else if( _stricmp( apszArgs[i], "pictures" ) != 0 && !rendererswitch_IsRenderer( apszArgs[i] ) ) {
			*ppszProblem = "A picture run only knows world=, folder=, frames=, camera=, dx9 and vulkan.";
		}
		if( *ppszProblem ) {
			return FALSE;
		}
	}

	if( !_szWorldName[0] || !_szFolder[0] ) {
		*ppszProblem = "A picture run needs world= and folder=.";
		return FALSE;
	}
	return TRUE;
}


BOOL picturerun_IsActive( void ) {
	return _bActive;
}


BOOL picturerun_IsDone( void ) {
	return _nNextPicture == _nPictureCount;
}


cchar *picturerun_GetWorldName( void ) {
	return _szWorldName;
}


void picturerun_ResetRandom( void ) {
	if( _bActive ) {
		fmath_SetRandomSeed( _RANDOM_SEED );
	}
}


void picturerun_BeginFrame( void ) {
	if( !_bActive ) {
		return;
	}

	if( !_bInLevel ) {
		GameloopFcn_t *pFcnDraw;
		gameloop_GetLoopHandlers( NULL, &pFcnDraw, NULL );
		if( pFcnDraw != game_Draw ) {
			return;
		}

		_bInLevel = TRUE;
		picturerun_ResetRandom();

		// The frame rate isn't the same each time.
		gameloop_EnableOverlayDrawElements( TRUE, FALSE );
		gameloop_ShowFPS( FALSE );
		FPerf_nDisplayPerfType = FPERF_TYPE_NONE;
	}
	_nFrame++;
}


void picturerun_HoldCamera( void ) {
	if( !_bActive || !_bHoldCamera ) {
		return;
	}

	if( _CameraInfo.m_pmtxMtx == NULL ) {
		const f32 fYaw = FMATH_DEG2RAD( _afCamera[3] );
		const f32 fPitch = FMATH_DEG2RAD( _afCamera[4] );

		_CameraMtx.Identity();
		_CameraMtx.m_vRight.Set( fmath_Cos( fYaw ), 0.0f, -fmath_Sin( fYaw ) );
		_CameraMtx.m_vFront.Set( fmath_Sin( fYaw ) * fmath_Cos( fPitch ), fmath_Sin( fPitch ), fmath_Cos( fYaw ) * fmath_Cos( fPitch ) );
		_CameraMtx.m_vUp.Set( -fmath_Sin( fYaw ) * fmath_Sin( fPitch ), fmath_Cos( fPitch ), -fmath_Cos( fYaw ) * fmath_Sin( fPitch ) );
		_CameraMtx.m_vPos.Set( _afCamera[0], _afCamera[1], _afCamera[2] );

		gamecam_GetActiveCamera()->GetFOV( &_CameraInfo.m_fHalfFOV );
		_CameraInfo.m_pmtxMtx = &_CameraMtx;
	}

	// The level's scripts can take the camera at any time, so take it back every time.
	gamecam_SwitchPlayerToManualCamera( GAME_CAM_PLAYER_1, &_CameraInfo );
}


static BOOL _SavePicture( void ) {
	char szPath[256];

	if( _pListFile == NULL ) {
		_mkdir( _szFolder );
		sprintf( szPath, "%s\\pictures.txt", _szFolder );
		_pListFile = fopen( szPath, "wt" );
		if( _pListFile == NULL ) {
			DEVPRINTF( "picturerun: Can't write '%s'.\n", szPath );
			return FALSE;
		}
		fprintf( _pListFile, "%s, %ux%u\n", _szWorldName, FVid_Mode.nPixelsAcross, FVid_Mode.nPixelsDown );
	}

	sprintf( szPath, "%s\\%s_%05u.tga", _szFolder, _szWorldName, _nFrame );
	if( !screengrab_SaveTga( szPath ) ) {
		DEVPRINTF( "picturerun: Can't save '%s'.\n", szPath );
		return FALSE;
	}

	const CFMtx43A &Mtx = gamecam_GetActiveCamera()->GetFinalXfm()->m_MtxR;
	const f32 fYaw = atan2f( Mtx.m_vFront.x, Mtx.m_vFront.z );
	const f32 fPitch = asinf( FMATH_MAX( -1.0f, FMATH_MIN( 1.0f, Mtx.m_vFront.y ) ) );
	fprintf( _pListFile, "frame %u camera=%.3f,%.3f,%.3f,%.3f,%.3f\n", _nFrame,
		Mtx.m_vPos.x, Mtx.m_vPos.y, Mtx.m_vPos.z, FMATH_RAD2DEG( fYaw ), FMATH_RAD2DEG( fPitch ) );
	fflush( _pListFile );
	return TRUE;
}


BOOL picturerun_EndFrame( void ) {
	BOOL bContinue = TRUE;

	if( !_bActive || !_bInLevel || _nFrame != _anPictureFrames[_nNextPicture] ) {
		return TRUE;
	}

	if( !_SavePicture() ) {
		bContinue = FALSE;
	} else if( ++_nNextPicture == _nPictureCount ) {
		DEVPRINTF( "picturerun: Saved %u pictures to '%s'.\n", _nPictureCount, _szFolder );
		bContinue = FALSE;
	}

	if( !bContinue && _pListFile ) {
		fclose( _pListFile );
		_pListFile = NULL;
	}
	return bContinue;
}

#endif
