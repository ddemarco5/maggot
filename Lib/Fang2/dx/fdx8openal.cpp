//////////////////////////////////////////////////////////////////////////////////////
// fdx8openal.cpp - PC port: OpenAL Soft output for the PC audio driver.
//
// See fdx8openal.h. The library is loaded at run time so a missing or broken
// soft_oal.dll costs the sound, not the game: when fdx8openal_Open() fails, the
// game runs without audio.
//////////////////////////////////////////////////////////////////////////////////////

#include <windows.h>	// PC port: came with fdx8.h
#include "fang.h"
#include "fclib.h"
#include "fdx8openal.h"

FDX8OpenAL_t FDX8AL;

static HMODULE _hDll;
static ALCdevice *_pDevice;
static ALCcontext *_pContext;
static BOOL _bDirectChannels;
static BOOL _bSpatialize;
static char _szOutput[ 64 ];

// ALC_SOFT_output_mode values the header leaves commented out.
#define _ALC_MONO_SOFT		0x1500
#define _ALC_STEREO_SOFT	0x1501
#define _ALC_QUAD_SOFT		0x1503

static cchar *_DescribeMode( ALCint nMode, ALCint nHrtf ) {
	if( nHrtf ) {
		return "headphones (HRTF)";
	}
	switch( nMode ) {
	case _ALC_MONO_SOFT:			return "mono";
	case _ALC_STEREO_SOFT:			return "stereo";
	case ALC_STEREO_BASIC_SOFT:		return "stereo";
	case ALC_STEREO_UHJ_SOFT:		return "stereo (UHJ)";
	case ALC_STEREO_HRTF_SOFT:		return "headphones (HRTF)";
	case _ALC_QUAD_SOFT:			return "quadraphonic";
	case ALC_SURROUND_5_1_SOFT:		return "5.1 surround";
	case ALC_SURROUND_6_1_SOFT:		return "6.1 surround";
	case ALC_SURROUND_7_1_SOFT:		return "7.1 surround";
	}
	return "unknown";
}

BOOL fdx8openal_Open( u32 nOutput, u32 uMonoSources, u32 uStereoSources ) {
	fdx8openal_Close();

	_hDll = LoadLibraryA( "soft_oal.dll" );
	if( _hDll == NULL ) {
		DEVPRINTF( "[ FAUDIO ] OpenAL: soft_oal.dll is not beside the game (error %u); the game runs without sound.\n", GetLastError() );
		return FALSE;
	}

	#define _RESOLVE( NAME )																\
		FDX8AL.NAME = (decltype( FDX8AL.NAME ))GetProcAddress( _hDll, #NAME );				\
		if( FDX8AL.NAME == NULL ) {															\
			DEVPRINTF( "[ FAUDIO ] OpenAL: soft_oal.dll has no %s; the game runs without sound.\n", #NAME );	\
			goto _Fail;																		\
		}

	_RESOLVE( alGetError );
	_RESOLVE( alGetString );
	_RESOLVE( alIsExtensionPresent );
	_RESOLVE( alGetProcAddress );
	_RESOLVE( alDistanceModel );
	_RESOLVE( alDopplerFactor );
	_RESOLVE( alSpeedOfSound );
	_RESOLVE( alListenerf );
	_RESOLVE( alListener3f );
	_RESOLVE( alListenerfv );
	_RESOLVE( alGenSources );
	_RESOLVE( alDeleteSources );
	_RESOLVE( alSourcef );
	_RESOLVE( alSource3f );
	_RESOLVE( alSourcei );
	_RESOLVE( alGetSourcei );
	_RESOLVE( alGetSourcef );
	_RESOLVE( alSourcePlay );
	_RESOLVE( alSourceStop );
	_RESOLVE( alSourcePause );
	_RESOLVE( alSourceRewind );
	_RESOLVE( alSourceQueueBuffers );
	_RESOLVE( alSourceUnqueueBuffers );
	_RESOLVE( alGenBuffers );
	_RESOLVE( alDeleteBuffers );
	_RESOLVE( alBufferData );
	_RESOLVE( alcOpenDevice );
	_RESOLVE( alcCloseDevice );
	_RESOLVE( alcCreateContext );
	_RESOLVE( alcDestroyContext );
	_RESOLVE( alcMakeContextCurrent );
	_RESOLVE( alcGetError );
	_RESOLVE( alcIsExtensionPresent );
	_RESOLVE( alcGetString );
	_RESOLVE( alcGetIntegerv );

	#undef _RESOLVE

	{
		_pDevice = FDX8AL.alcOpenDevice( NULL );
		if( _pDevice == NULL ) {
			DEVPRINTF( "[ FAUDIO ] OpenAL: could not open the default output device; the game runs without sound.\n" );
			goto _Fail;
		}

		BOOL bOutputModeExt = FDX8AL.alcIsExtensionPresent( _pDevice, "ALC_SOFT_output_mode" );
		BOOL bHrtfExt = FDX8AL.alcIsExtensionPresent( _pDevice, "ALC_SOFT_HRTF" );

		ALCint nMode = 0, nHrtf = -1;
		switch( nOutput ) {
		case FAUDIO_OUTPUT_STEREO:			nMode = ALC_STEREO_BASIC_SOFT;	nHrtf = ALC_FALSE;	break;
		case FAUDIO_OUTPUT_HEADPHONES:		nMode = ALC_STEREO_HRTF_SOFT;	nHrtf = ALC_TRUE;	break;
		case FAUDIO_OUTPUT_SURROUND_5_1:	nMode = ALC_SURROUND_5_1_SOFT;	nHrtf = ALC_FALSE;	break;
		case FAUDIO_OUTPUT_SURROUND_7_1:	nMode = ALC_SURROUND_7_1_SOFT;	nHrtf = ALC_FALSE;	break;
		default:							break;	// automatic: let OpenAL Soft read the Windows setup
		}

		ALCint anAttr[ 16 ];
		u32 n = 0;
		if( nMode && bOutputModeExt ) {
			anAttr[ n++ ] = ALC_OUTPUT_MODE_SOFT;
			anAttr[ n++ ] = nMode;
		}
		if( nHrtf >= 0 && bHrtfExt ) {
			anAttr[ n++ ] = ALC_HRTF_SOFT;
			anAttr[ n++ ] = nHrtf;
		}
		anAttr[ n++ ] = ALC_MONO_SOURCES;
		anAttr[ n++ ] = (ALCint)uMonoSources;
		anAttr[ n++ ] = ALC_STEREO_SOURCES;
		anAttr[ n++ ] = (ALCint)uStereoSources;
		anAttr[ n++ ] = 0;

		_pContext = FDX8AL.alcCreateContext( _pDevice, anAttr );
		if( _pContext == NULL || !FDX8AL.alcMakeContextCurrent( _pContext ) ) {
			DEVPRINTF( "[ FAUDIO ] OpenAL: could not create a context (ALC error 0x%x); the game runs without sound.\n", FDX8AL.alcGetError( _pDevice ) );
			goto _Fail;
		}

		_bDirectChannels = FDX8AL.alIsExtensionPresent( "AL_SOFT_direct_channels" );
		_bSpatialize = FDX8AL.alIsExtensionPresent( "AL_SOFT_source_spatialize" );

		ALCint nModeUsed = 0, nHrtfUsed = 0, nFreq = 0;
		if( bOutputModeExt ) {
			FDX8AL.alcGetIntegerv( _pDevice, ALC_OUTPUT_MODE_SOFT, 1, &nModeUsed );
		}
		if( bHrtfExt ) {
			FDX8AL.alcGetIntegerv( _pDevice, ALC_HRTF_SOFT, 1, &nHrtfUsed );
		}
		FDX8AL.alcGetIntegerv( _pDevice, ALC_FREQUENCY, 1, &nFreq );
		fclib_strncpy( _szOutput, _DescribeMode( nModeUsed, nHrtfUsed ), sizeof( _szOutput ) - 1 );
		_szOutput[ sizeof( _szOutput ) - 1 ] = 0;

		cchar *pszVersion = FDX8AL.alGetString( AL_VERSION );
		cchar *pszDevice = FDX8AL.alcGetString( _pDevice, ALC_DEVICE_SPECIFIER );
		DEVPRINTF( "[ FAUDIO ] OpenAL %s on \"%s\": %s at %d Hz%s%s.\n",
				   pszVersion ? pszVersion : "?", pszDevice ? pszDevice : "?", _szOutput, nFreq,
				   _bDirectChannels ? "" : ", no direct channels", _bSpatialize ? "" : ", no spatialize control" );

		if( nMode && nModeUsed && nModeUsed != nMode && !( nMode == ALC_STEREO_HRTF_SOFT && nHrtfUsed ) ) {
			DEVPRINTF( "[ FAUDIO ] OpenAL: asked for %s, the device gave %s.\n", _DescribeMode( nMode, nHrtf == ALC_TRUE ), _szOutput );
		}
	}

	return TRUE;

_Fail:
	fdx8openal_Close();
	return FALSE;
}

void fdx8openal_Close( void ) {
	if( _pContext ) {
		if( FDX8AL.alcMakeContextCurrent ) {
			FDX8AL.alcMakeContextCurrent( NULL );
		}
		if( FDX8AL.alcDestroyContext ) {
			FDX8AL.alcDestroyContext( _pContext );
		}
		_pContext = NULL;
	}
	if( _pDevice ) {
		if( FDX8AL.alcCloseDevice ) {
			FDX8AL.alcCloseDevice( _pDevice );
		}
		_pDevice = NULL;
	}
	if( _hDll ) {
		FreeLibrary( _hDll );
		_hDll = NULL;
	}
	fang_MemZero( &FDX8AL, sizeof( FDX8AL ) );
	_bDirectChannels = FALSE;
	_bSpatialize = FALSE;
	_szOutput[ 0 ] = 0;
}

BOOL fdx8openal_IsOpen( void ) {
	return ( _pContext != NULL );
}

BOOL fdx8openal_HasDirectChannels( void ) {
	return _bDirectChannels;
}

BOOL fdx8openal_HasSpatialize( void ) {
	return _bSpatialize;
}

cchar *fdx8openal_GetOutputDescription( void ) {
	return _szOutput;
}
