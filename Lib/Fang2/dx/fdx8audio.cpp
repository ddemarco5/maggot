//////////////////////////////////////////////////////////////////////////////////////
// fdx8audio.cpp - 
//
// Author: Albert Yale
//////////////////////////////////////////////////////////////////////////////////////
// THIS CODE IS PROPRIETARY PROPERTY OF SWINGIN' APE STUDIOS, INC.
// Copyright (c) 2002
//
// The contents of this file may not be disclosed to third
// parties, copied or duplicated in any form, in whole or in part,
// without the prior written permission of Swingin' Ape Studios, Inc.
//////////////////////////////////////////////////////////////////////////////////////
// Modification History:
//
// Date     Who         Description
// -------- ----------  --------------------------------------------------------------
// 05/20/02 ayale       Created.
//////////////////////////////////////////////////////////////////////////////////////

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

#include "fang.h"
#include "fdx8.h"
#include "floop.h"
#include "faudio.h"
#include "fresload.h"
#include "fclib.h"
#include "ffile.h"
#include "fdisc_sound.h"
#include "floop.h"

#include <dsound.h>
#include <mmreg.h>
// (msacm.h no longer needed: Xbox ADPCM is decoded in-engine)
#include <math.h>
#include <stddef.h>

#include "fdx8openal.h"	// PC port: OpenAL Soft output, see _bOpenAL

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

#define _EMITTERS_LISTENERS_WORK_DELAY				( 0.10f ) //  10 fps.

#define _DSOUND_REAL_EMITTERS_MAX_3D				( 64 )
#define _DSOUND_REAL_EMITTERS_MAX_2D				( 188 )

// Does not include bank headers, but does include wave headers and wave data.
#define _MAX_TOTAL_WAVE_DATA_SIZE					( 2047 * ( 4 * 1024 ) )

#define _UNIQUE_VOLUME_LEVELS						( 128 )
#define _UNIQUE_FLOAT_VOL_LEVEL_INDICES				( (f32)( _UNIQUE_VOLUME_LEVELS - 1 ) )

#define _SIGNIFICANT_DISTANCE_CHANGE				( 0.001f )
#define _SIGNIFICANT_DISTANCE_CHANGE_SQ				( _SIGNIFICANT_DISTANCE_CHANGE * _SIGNIFICANT_DISTANCE_CHANGE )
#define _SIGNIFICANT_DOT_CHANGE						( 1.0f - 0.00001f ) //+- 2.562 degrees
#define _SIGNIFICANT_DOT_CHANGE_SQ					( _SIGNIFICANT_DOT_CHANGE * _SIGNIFICANT_DOT_CHANGE )
#define _SIGNIFICANT_FACTOR_CHANGE					( 0.001f )
#define _SIGNIFICANT_FACTOR_CHANGE_SQ				( _SIGNIFICANT_FACTOR_CHANGE * _SIGNIFICANT_FACTOR_CHANGE )
#define _SIGNIFICANT_VOLUME_CHANGE					( 1.0f / 127.0f )
#define _SIGNIFICANT_VOLUME_CHANGE_SQ				( _SIGNIFICANT_VOLUME_CHANGE * _SIGNIFICANT_VOLUME_CHANGE )

#if 1
#define _EMITTERS_CREATE_MAX_ERRORS					( 5 )
#else
#define _EMITTERS_CREATE_MAX_ERRORS					( 5000000 )
#endif

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

enum _EmitterProperties_e
{
	_EMITTER_PROPERTIES_3D					= 0x0001,
	_EMITTER_PROPERTIES_FIRENFORGET			= 0x0002,
	_EMITTER_PROPERTIES_AUTOPOSUPDATE 		= 0x0004,
	_EMITTER_PROPERTIES_DUCKABLE			= 0x0008,
	_EMITTER_PROPERTIES_LOOPING				= 0x0010,
	_EMITTER_PROPERTIES_IGNOREINPAUSEMODE	= 0x0020,
			
	_EMITTER_PROPERTIES_NONE				= 0x0000
}; // _EmitterProperties_e

enum _EmitterStateChange_e
{
	// Consumed by faudio_Work().
	_EMITTER_STATE_CHANGE_NONE			= 0x00000000,
	_EMITTER_STATE_CHANGE_PLAY			= 0x00000001,
	_EMITTER_STATE_CHANGE_STOP			= 0x00000002,
	_EMITTER_STATE_CHANGE_PAUSE			= 0x00000004,
	_EMITTER_STATE_CHANGE_UNPAUSE		= 0x00000008,
	_EMITTER_STATE_CHANGE_VOLUME		= 0x00000010,
	_EMITTER_STATE_CHANGE_FREQUENCY		= 0x00000020,
	_EMITTER_STATE_CHANGE_POSITION		= 0x00000040,
	_EMITTER_STATE_CHANGE_PAN			= 0x00000080,
//	_EMITTER_STATE_CHANGE_RADIUS		= 0x00000100,
	_EMITTER_STATE_CHANGE_DOPPLER		= 0x00000200,
	_EMITTER_STATE_CHANGE_REVERB		= 0x00000400,

	// Consumed by CFAudioEmitter::SetVolume().
	_EMITTER_STATE_CHANGE_DUCKABLE		= 0x00000800,
	_EMITTER_STATE_CHANGE_DUCKING		= 0x00001000

}; // _EmitterStateChange_e

enum _StreamStateChange_e
{
	// Consumed by faudio_Work().
	_STREAM_STATE_CHANGE_NONE			= 0x00000000,
	_STREAM_STATE_CHANGE_PLAY			= 0x00000001,
	_STREAM_STATE_CHANGE_STOP			= 0x00000002,
	_STREAM_STATE_CHANGE_PAUSE			= 0x00000004,
	_STREAM_STATE_CHANGE_UNPAUSE		= 0x00000008,
	_STREAM_STATE_CHANGE_VOLUME			= 0x00000010,
	_STREAM_STATE_CHANGE_FREQUENCY		= 0x00000020,
	_STREAM_STATE_CHANGE_PAN			= 0x00000040

}; // _StreamStateChange_e

enum _ListenerStateChange_e
{
	_LISTENER_STATE_CHANGE_NONE			= 0x00000000,
	_LISTENER_STATE_CHANGE_ORIENTATION  = 0x00000001

}; // _ListenerStateChange_e

enum _ListenerIntersection_e
{
	_LISTENER_INTERSECTION_NONE			= 0x00000000,
	_LISTENER_INTERSECTION_ENTERED		= 0x00000001,
	_LISTENER_INTERSECTION_EXITED		= 0x00000002,
	_LISTENER_INTERSECTION_SWITCHED		= 0x00000004,
	_LISTENER_INTERSECTION_PRESENT		= 0x00000008

}; // _ListenerIntersection_e

struct _VirtualEmitter_t;
struct _RealEmitter_t;

struct _VirtualListener_t
{
	CFWorldUser *poWorldUser;
	CFXfm *poXfmCurrentOrientation_WS;
	CFVec3A *poVecPreviousPosition_WS;	// Used for velocity / Doppler.
	CFVec3A *poVecVelocity_WS;			// Used for velocity / Doppler.

	u32 uStateChange; // See _ListenerStateChange_e.

}; // _VirtualListener_t

struct _RealEmitter_t
{
	LPDIRECTSOUNDBUFFER8 poDSBuffer;
	LPDIRECTSOUND3DBUFFER8 poDS3DBuffer;

	// PC port: the same voice on OpenAL (see _Voice*). The source is made the
	// first time this slot is used and kept until the audio system goes.
	ALuint uALSource;
	s32 nALVolume;		// last volume set, hundredths of a dB (as DirectSound takes it)
	f32 fALPanGain;		// makes up for the pan law of a positioned 2D sound
	u8 bALActive;		// a sound is attached to the source
	u8 bAL3D;
	u8 bALDirect;		// 2D sound fed straight to the front left/right speakers
	u8 __nPad;

	FLink_t oLink;

}; // _RealEmitter_t

struct _RealEmitterLimit_t
{
	u32 uPlaying, uPlayable;

}; // _RealEmitterLimit_t

struct _VirtualEmitter_t
{
	CFAudioEmitter *poAudioEmitter; // Derives from CFWorldUser.

	FAudio_WaveHandle_t oWaveHandle;

	_RealEmitter_t *poRealEmitter;
	CFAudioEmitter **ppUserAudioEmitter;	// NULL=none

	//// 3D only.
	//
	u32		uTimeStampCurrent,
			uTimeStampPrevious;

	_VirtualListener_t	*poVirtualListenerCurrent,
						*poVirtualListenerPrevious;

	_ListenerIntersection_e oeListenerIntersection;
	f32 fVirtualListenerDistanceSq;
	FLinkRoot_t *paoVirtualEmittersListActive; // Optimization.
	//
	////

	f32		fRadiusOuter,
			fRadiusInner,
			fVolume, fVolumeDucked,
			fPanLeftRight,
			fFrequencyFactor, fDopplerFactor, fReverb,
			fSecondsPlayed, fSecondsToPlay;

	f32		fRolloffGain;	// PC port: distance gain last applied, see _RolloffCurveGain().

	u32		uStateChanges;	// See _EmitterStateChange_e.

	u8 uPriority;
	u8 oeState;
	u8 uProperties;	// See _EmitterProperties_e.
	u8 uPauseLevel; //represents current pause mode level;

	CFVec3A			*poVecCurrentPosition_WS,
					*poVecPreviousPosition_WS;	// Used for velocity / Doppler.
	const CFVec3A 	*poVecAutoPosition_WS;		// Stores the pointer for an AutoUpdate3D sound  

	CFAudioEmitter::FAudio_EmitterEndOfPlayCallback_t *pEndOfPlayCallback;

	FLink_t oLink;

}; // _VirtualEmitter_t

// global vars
u8 FAudio_EmitterDefaultPriorityLevel = 0;
BOOL8 FAudio_bModuleStarted = FALSE;
BOOL8 FAudio_bModuleInstalled = FALSE;
BOOL8 FAudio_bMasterSfxVolChanged = FALSE;
BOOL8 FAudio_bMasterMusicVolChanged = FALSE;
f32 FAudio_fMasterSfxUnitVol = 1.0f;
f32 FAudio_fMasterMusicUnitVol = 1.0f;

// Wave banks.
static u32 _uSoundBytes, _uMaxSoundBytes, _uMaxBanks;
static FLinkRoot_t _oWaveBanksList;
static FResLoadReg_t _oLoadReg;

// Directsound.
static LPDIRECTSOUND8 _poDS;

// PC port: which device the voices and streams play on. DirectSound is the
// original PC path ("Classic", stereo); OpenAL Soft (fdx8openal.cpp) adds 5.1 /
// 7.1 and HRTF for headphones. Chosen once, in faudio_Install().
static BOOL _bOpenAL;

// Real Listeners.
static LPDIRECTSOUND3DLISTENER _poDSRealListener;

// Virtual Listeners.
static u32 _uMaxVirtualListeners, _uActiveVirtualListeners;
static _VirtualListener_t _aoVirtualListeners[ FAUDIO_MAX_LISTENERS ];

// Real Emitters.
static _RealEmitter_t _aoRealEmitters2D[ _DSOUND_REAL_EMITTERS_MAX_2D ];
static FLinkRoot_t _oRealEmittersListFree2D;
static FLinkRoot_t _oRealEmittersListActive2D;

static _RealEmitter_t _aoRealEmitters3D[ _DSOUND_REAL_EMITTERS_MAX_3D ];
static FLinkRoot_t _oRealEmittersListFree3D;
static FLinkRoot_t _oRealEmittersListActive3D;

static DS3DBUFFER _oDSEmitterAttributes;
static DSBUFFERDESC _oBufferDescription;

static _RealEmitterLimit_t *_paoRealEmittersLimits; // Pointer to an array of _uMaxPriorityLevels elements.

// Virtual Emitters.
static u32 _uMaxPriorityLevels; // !!Nate - This will only store an 8-bit value
static u32 _uMaxVirtualEmitters;

static _VirtualEmitter_t *_paoVirtualEmitters; // Pointer to an array of _uMaxVirtualEmitters elements.
static FLinkRoot_t _oVirtualEmittersListFree;
static FLinkRoot_t *_paoVirtualEmittersListActive2D; // Pointer to an array of _uMaxPriorityLevels elements. Each lists are sorted by volumes.
static FLinkRoot_t *_paoVirtualEmittersListActive3D; // Pointer to an array of _uMaxPriorityLevels elements. Each lists are sorted by volumes.

static FAudio_PauseLevel_e _ePauseLevelEmitters;
static f32 _fDuckingFactor;
static u32 _uEmittersCreateErrors2D, _uEmittersCreateErrors3D;

// Work.
static f32 _fEmittersListenersWorkDelay, _fOOEmittersListenersWorkDelay; // (use fangdef instead?) Should be replaced by a scheduler eventually to avoid running in synch with other low-fps work()!!!!!!!!!!
static BOOL _bSkipEmittersListenersWorkDelay;
static u32 _uTimeStamp;
static s32 _anVolumes[ _UNIQUE_VOLUME_LEVELS ]; // Optimization.

// PC port: 3D distance attenuation. The Xbox build gives every 3D buffer this
// rolloff curve (IDirectSoundBuffer::SetRolloffCurve, fxbaudio.cpp), spread
// from FAUDIO_MIN_RADIUS to the emitter's outer radius: nearly full volume
// close up, silent at the radius. Desktop DirectSound only has inverse-distance
// rolloff from a 1 ft minimum distance (-26 dB at 20 ft, still audible past the
// radius), which left effects far quieter than the 2D music and ambience. So
// the listener's rolloff factor is zero and the curve is applied as volume.
static const f32 _afRolloffCurve[] = { 1.0f, 0.9f, 0.8f, 0.7f, 0.5f, 0.35f, 0.3f, 0.25f, 0.075f, 0.05f, 0.0f };
#define _ROLLOFF_CURVE_POINTS		( sizeof( _afRolloffCurve ) / sizeof( _afRolloffCurve[ 0 ] ) )

static f32 _RolloffCurveGain( f32 fDistance, f32 fRadiusOuter ) {
	f32 fRange = fRadiusOuter - FAUDIO_MIN_RADIUS;
	if( fRange <= 0.0f ) {
		return ( fDistance <= FAUDIO_MIN_RADIUS ) ? 1.0f : 0.0f;
	}
	f32 fPos = ( fDistance - FAUDIO_MIN_RADIUS ) / fRange * (f32)( _ROLLOFF_CURVE_POINTS - 1 );
	if( fPos <= 0.0f ) {
		return _afRolloffCurve[ 0 ];
	}
	if( fPos >= (f32)( _ROLLOFF_CURVE_POINTS - 1 ) ) {
		return _afRolloffCurve[ _ROLLOFF_CURVE_POINTS - 1 ];
	}
	u32 uIndex = (u32)fPos;
	f32 fFrac = fPos - (f32)uIndex;
	return _afRolloffCurve[ uIndex ] + ( ( _afRolloffCurve[ uIndex + 1 ] - _afRolloffCurve[ uIndex ] ) * fFrac );
}

// Codec.
//
// PC port: the Windows build decoded Xbox ADPCM through xbadpcm.acm, an ACM
// driver from the Xbox SDK that no player machine has - without it the audio
// system refused to install and the game ran silent. Wave banks are decoded
// here instead. Xbox ADPCM (WAVE_FORMAT_XBOX_ADPCM, 0x0069) is IMA ADPCM with
// fixed 36-byte blocks per channel yielding 64 samples: per channel a 4-byte
// header { s16 first sample; u8 step index; u8 reserved } for every channel,
// then 32 bytes of 4-bit codes per channel, low nibble first, interleaved in
// 4-byte chunks (4 bytes of channel 0, 4 of channel 1, ...). The header
// sample is output as sample 0 and 63 codes follow; the final code in each
// block is padding. Verified against retail data: decoding a block with this
// layout ends on exactly the next block's header step index in 100% of blocks
// for both mono banks and stereo music streams (~4% for other layouts).

#define _XBADPCM_BLOCK_BYTES_PER_CHANNEL	36
#define _XBADPCM_SAMPLES_PER_BLOCK			64

static const s32 _anImaStepTable[ 89 ] = {
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
	50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
	337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
	2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
	15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

static const s32 _anImaIndexTable[ 16 ] = {
	-1, -1, -1, -1, 2, 4, 6, 8,
	-1, -1, -1, -1, 2, 4, 6, 8
};

static BOOL _IsDecodableFormat( const FDX8Data_WaveFormatEx_t *poFormat ) {
	u32 uChannels = poFormat->WaveFormatEx.nChannels;

	if( uChannels < 1 || uChannels > 8 ) {
		return FALSE;
	}
	if( poFormat->WaveFormatEx.wFormatTag == FDX8DATA_WAVEFORMATEX_ID_PCM ) {
		return ( poFormat->WaveFormatEx.wBitsPerSample == 16 );
	}
	return ( poFormat->WaveFormatEx.wFormatTag == FDX8DATA_WAVEFORMATEX_ID_XBOX_ADPCM );
}

// Bytes of 16-bit PCM that uSourceBytes of the given format decodes to.
static u32 _DecodedByteCount( const FDX8Data_WaveFormatEx_t *poFormat, u32 uSourceBytes ) {
	u32 uChannels = poFormat->WaveFormatEx.nChannels;

	if( poFormat->WaveFormatEx.wFormatTag == FDX8DATA_WAVEFORMATEX_ID_PCM ) {
		return ( uSourceBytes & ~( ( 2 * uChannels ) - 1 ) );
	}

	u32 uBlockBytes = _XBADPCM_BLOCK_BYTES_PER_CHANNEL * uChannels;
	u32 uSamples = ( uSourceBytes / uBlockBytes ) * _XBADPCM_SAMPLES_PER_BLOCK;
	u32 uRemainder = uSourceBytes % uBlockBytes;

	if( uRemainder > ( 4 * uChannels ) ) {
		// A trailing partial block: header sample plus whatever codes are present.
		u32 uPartial = 1 + ( ( ( uRemainder - ( 4 * uChannels ) ) * 2 ) / uChannels );
		uSamples += FMATH_MIN( uPartial, (u32)_XBADPCM_SAMPLES_PER_BLOCK );
	}

	return ( uSamples * 2 * uChannels );
}

static void _DecodeWave( const FDX8Data_WaveFormatEx_t *poFormat, const u8 *pSource, u32 uSourceBytes, s16 *pDest, u32 uDestBytes ) {
	u32 uChannels = poFormat->WaveFormatEx.nChannels;
	u32 uDestSamples = uDestBytes / ( 2 * uChannels );

	if( poFormat->WaveFormatEx.wFormatTag == FDX8DATA_WAVEFORMATEX_ID_PCM ) {
		fang_MemCopy( pDest, pSource, uDestSamples * 2 * uChannels );
		return;
	}

	u32 uBlockBytes = _XBADPCM_BLOCK_BYTES_PER_CHANNEL * uChannels;
	s32 anPredictor[ 8 ], anIndex[ 8 ];
	u32 uChannel, uSample, uWritten = 0;

	while( uWritten < uDestSamples && uSourceBytes > ( 4 * uChannels ) ) {
		const u8 *pBlock = pSource;
		u32 uThisBlock = FMATH_MIN( uSourceBytes, uBlockBytes );
		u32 uCodes = ( ( uThisBlock - ( 4 * uChannels ) ) * 2 ) / uChannels;
		u32 uBlockSamples = FMATH_MIN( 1 + uCodes, (u32)_XBADPCM_SAMPLES_PER_BLOCK );

		for( uChannel = 0; uChannel < uChannels; ++uChannel ) {
			anPredictor[ uChannel ] = (s16)( pBlock[ 0 ] | ( pBlock[ 1 ] << 8 ) );
			anIndex[ uChannel ] = FMATH_MIN( (s32)pBlock[ 2 ], 88 );
			pBlock += 4;
			pDest[ uChannel ] = (s16)anPredictor[ uChannel ];
		}
		pDest += uChannels;
		++uWritten;

		for( uSample = 1; uSample < uBlockSamples && uWritten < uDestSamples; ++uSample, ++uWritten ) {
			for( uChannel = 0; uChannel < uChannels; ++uChannel ) {
				// Codes are grouped in 4-byte (8-code) chunks per channel: L L L L R R R R L L L L ...
				u32 uCode = uSample - 1;
				u32 uByte = ( ( uCode >> 3 ) * 4 * uChannels ) + ( 4 * uChannel ) + ( ( uCode & 7 ) >> 1 );
				s32 nNibble = ( pBlock[ uByte ] >> ( ( uCode & 1 ) << 2 ) ) & 0x0F;
				s32 nStep = _anImaStepTable[ anIndex[ uChannel ] ];
				s32 nDiff = nStep >> 3;

				if( nNibble & 4 ) nDiff += nStep;
				if( nNibble & 2 ) nDiff += nStep >> 1;
				if( nNibble & 1 ) nDiff += nStep >> 2;
				if( nNibble & 8 ) nDiff = -nDiff;

				anPredictor[ uChannel ] += nDiff;
				FMATH_CLAMP( anPredictor[ uChannel ], -32768, 32767 );
				anIndex[ uChannel ] += _anImaIndexTable[ nNibble ];
				FMATH_CLAMP( anIndex[ uChannel ], 0, 88 );

				pDest[ uChannel ] = (s16)anPredictor[ uChannel ];
			}
			pDest += uChannels;
		}

		pSource += uThisBlock;
		uSourceBytes -= uThisBlock;
	}

	// Zero anything the source did not cover (sizes come from _DecodedByteCount, so this is only a guard).
	if( uWritten < uDestSamples ) {
		fang_MemZero( pDest, ( uDestSamples - uWritten ) * 2 * uChannels );
	}
}

// PC port: stream playback (defined with the CFAudioStream methods at the end of this file).
static BOOL _StreamsInstall( u32 uMaxStreams );
static void _StreamsUninstall( void );
static void _StreamsWork( void );

// Temp.
static CFVec3A _oTempVec3A, _oTempVec3A_Velocity;
static CFSphere _oTempSphere;
static _VirtualListener_t *_poTempVirtualListener;

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

static BOOL _BankLoadCallback( FResHandle_t hRes, void *pLoadedBase, u32 nLoadedBytes, cchar *pszResName );
static void _BankUnloadCallback( void *pResMem );
static BOOL _WorldLoadAndUnloadCallback( FWorldEvent_e oeEvent );
static void _AutoDestroyEmitterEndOfPlayCallback( CFAudioEmitter *poAudioEmitter );
static BOOL _EmitterIntersectionCallback( CFWorldTracker *poWorldTracker, FVisVolume_t *pVolume );
static void _TrackEmittersProgress( FLinkRoot_t *poVirtualEmittersListActive );
static void _ApplyRealEmittersChanges( FLinkRoot_t *poVirtualEmittersListActive );
static void _InvokeEmittersEndofplayCallbacks( FLinkRoot_t *poVirtualEmittersListActive );
static void _DestroyAllEmittersFromABank( FAudio_BankHandle_t hBank );
#if !FANG_PRODUCTION_BUILD
	static void _ReportEmitterPoolExhausted( cchar *pszWho );	// PC port: see below
#else
	#define _ReportEmitterPoolExhausted( pszWho )
#endif

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// PC port: voices.
//
// A real emitter is one sound actually playing on the output device. The
// original code drove DirectSound directly in half a dozen places; everything
// now goes through these, which drive DirectSound or OpenAL - whichever
// faudio_Install() opened. Volumes stay in DirectSound's hundredths of a dB so
// both paths come out at the same loudness.
//
// OpenAL specifics:
// - 3D sounds are positioned relative to the listener (the positions are
//   already in listener space), with no distance model: the Xbox rolloff curve
//   is in the volume, as on DirectSound (_RolloffCurveGain).
// - An unpanned 2D sound plays as a stereo copy fed straight to the front
//   left/right speakers, bypassing surround panning and HRTF - what the Xbox
//   did with its front mix bins, and exactly DirectSound's level. A panned one
//   is placed at the matching angle with its level made up to DirectSound's.
// - Game units are feet (see the DirectSound distance factor), so the speed of
//   sound is given in feet for Doppler.

#define _AL_SPEED_OF_SOUND_FEET		( 343.3f / 0.3048f )

// Per-wave OpenAL buffers, made the first time a wave plays and kept with its
// bank: [ 2 * index ] the wave as it is, [ 2 * index + 1 ] a mono wave copied to
// both channels. The table sits after the bank's PCM (see _BankLoadCallback).
static ALuint *_ALWaveBufferTable( const FDataWvbFile_Bank_t *poBank ) {
	return (ALuint *)( ( (uintptr_t)poBank->pData + poBank->uDataLength + 3 ) & ~3 );
}

static const FDX8Data_WaveFormatEx_t *_WaveFormat( const FDataWvbFile_Wave_t *poWave ) {
	const FDataWvbFile_Bank_t *poBank = (const FDataWvbFile_Bank_t *)poWave->oBankHandle;
	return (const FDX8Data_WaveFormatEx_t *)( (uintptr_t)poBank->pData + ( poWave->uIndex * sizeof( FDX8Data_WaveFormatEx_t ) ) );
}

static const void *_WavePcm( const FDataWvbFile_Wave_t *poWave ) {
	const FDataWvbFile_Bank_t *poBank = (const FDataWvbFile_Bank_t *)poWave->oBankHandle;
	return (const void *)( (uintptr_t)poBank->pData + ( poBank->uWaves * sizeof( FDX8Data_WaveFormatEx_t ) ) + poWave->uOffset );
}

static ALuint _ALWaveBuffer( const FDataWvbFile_Wave_t *poWave, BOOL bStereoCopy ) {
	const FDataWvbFile_Bank_t *poBank = (const FDataWvbFile_Bank_t *)poWave->oBankHandle;
	ALuint *puBuffer = &_ALWaveBufferTable( poBank )[ ( poWave->uIndex * 2 ) + ( bStereoCopy ? 1 : 0 ) ];

	if( *puBuffer ) {
		return *puBuffer;
	}

	const FDX8Data_WaveFormatEx_t *poFormat = _WaveFormat( poWave );
	u32 uChannels = poFormat->WaveFormatEx.nChannels;
	u32 uRate = poFormat->WaveFormatEx.nSamplesPerSec;

	if( uChannels > 2 ) {
		DEVPRINTF( "[ FAUDIO ] OpenAL: wave '%s' has %u channels; only mono and stereo play.\n", poWave->szName, uChannels );
		return 0;
	}

	FDX8AL.alGetError();
	FDX8AL.alGenBuffers( 1, puBuffer );
	if( FDX8AL.alGetError() != AL_NO_ERROR ) {
		*puBuffer = 0;
		return 0;
	}

	if( bStereoCopy && uChannels == 1 ) {
		u32 uFrames = poWave->uLength / 2;
		s16 *pnStereo = (s16 *)fang_Malloc( uFrames * 4 + 4, 0 );
		if( pnStereo == NULL ) {
			FDX8AL.alDeleteBuffers( 1, puBuffer );
			*puBuffer = 0;
			return 0;
		}
		const s16 *pnMono = (const s16 *)_WavePcm( poWave );
		for( u32 i = 0; i < uFrames; ++i ) {
			pnStereo[ 2 * i ] = pnStereo[ ( 2 * i ) + 1 ] = pnMono[ i ];
		}
		FDX8AL.alBufferData( *puBuffer, AL_FORMAT_STEREO16, pnStereo, uFrames * 4, uRate );
		fang_Free( pnStereo );
	} else {
		FDX8AL.alBufferData( *puBuffer, ( uChannels == 2 ) ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16, _WavePcm( poWave ), poWave->uLength, uRate );
	}

	if( FDX8AL.alGetError() != AL_NO_ERROR ) {
		FDX8AL.alDeleteBuffers( 1, puBuffer );
		*puBuffer = 0;
		return 0;
	}

	return *puBuffer;
}

// Frees a bank's OpenAL buffers. Its emitters must be gone already.
static void _ALDeleteWaveBuffers( FDataWvbFile_Bank_t *poBank ) {
	ALuint *puTable = _ALWaveBufferTable( poBank );

	if( fdx8openal_IsOpen() ) {
		for( u32 i = 0; i < ( 2 * poBank->uWaves ); ++i ) {
			if( puTable[ i ] ) {
				FDX8AL.alDeleteBuffers( 1, &puTable[ i ] );
			}
		}
	}
	fang_MemZero( puTable, 2 * poBank->uWaves * sizeof( ALuint ) );
}

static f32 _ALGainFromVolume( s32 nVolume ) {
	if( nVolume <= DSBVOLUME_MIN ) {
		return 0.0f;
	}
	return powf( 10.0f, (f32)nVolume * ( 1.0f / 2000.0f ) );
}

// Attaches poVirtual's wave to poReal. FALSE if the device can't take it.
static BOOL _VoiceCreate( _RealEmitter_t *poReal, const _VirtualEmitter_t *poVirtual, BOOL b3D ) {
	const FDataWvbFile_Wave_t *poWave = (const FDataWvbFile_Wave_t *)poVirtual->oWaveHandle;

	if( _bOpenAL ) {
		if( poReal->uALSource == 0 ) {
			FDX8AL.alGetError();
			FDX8AL.alGenSources( 1, &poReal->uALSource );
			if( FDX8AL.alGetError() != AL_NO_ERROR ) {
				poReal->uALSource = 0;
				DEVPRINTF( "[ FAUDIO ] OpenAL: alGenSources() failed !!!\n" );
				return FALSE;
			}
		}

		u32 uChannels = _WaveFormat( poWave )->WaveFormatEx.nChannels;
		BOOL bDirect = !b3D && fdx8openal_HasDirectChannels() &&
					   ( ( uChannels == 2 ) || ( FMATH_FABS( poVirtual->fPanLeftRight ) < 0.001f ) );
		ALuint uBuffer = _ALWaveBuffer( poWave, bDirect && ( uChannels == 1 ) );
		if( uBuffer == 0 ) {
			return FALSE;
		}

		ALuint uSource = poReal->uALSource;
		FDX8AL.alSourceStop( uSource );
		FDX8AL.alSourcei( uSource, AL_BUFFER, (ALint)uBuffer );
		FDX8AL.alSourcei( uSource, AL_SOURCE_RELATIVE, AL_TRUE );
		FDX8AL.alSourcef( uSource, AL_ROLLOFF_FACTOR, 0.0f );
		FDX8AL.alSourcef( uSource, AL_MAX_GAIN, 4.0f );		// the pan make-up gain can pass 1
		if( fdx8openal_HasDirectChannels() ) {
			FDX8AL.alSourcei( uSource, AL_DIRECT_CHANNELS_SOFT, bDirect ? AL_TRUE : AL_FALSE );
		}
		if( fdx8openal_HasSpatialize() ) {
			FDX8AL.alSourcei( uSource, AL_SOURCE_SPATIALIZE_SOFT, bDirect ? AL_FALSE : ( b3D ? AL_AUTO_SOFT : AL_TRUE ) );
		}
		FDX8AL.alSource3f( uSource, AL_POSITION, 0.0f, 0.0f, -1.0f );
		FDX8AL.alSource3f( uSource, AL_VELOCITY, 0.0f, 0.0f, 0.0f );
		FDX8AL.alSourcef( uSource, AL_PITCH, 1.0f );
		FDX8AL.alSourcef( uSource, AL_GAIN, 0.0f );

		poReal->nALVolume = DSBVOLUME_MIN;
		poReal->fALPanGain = 1.0f;
		poReal->bALActive = TRUE;
		poReal->bAL3D = (u8)b3D;
		poReal->bALDirect = (u8)bDirect;
		return TRUE;
	}

	FDataWvbFile_Bank_t *poBank = (FDataWvbFile_Bank_t *)poWave->oBankHandle;
	LPVOID pData;
	DWORD dwData;

	if( b3D ) {
		_oBufferDescription.dwFlags = ( DSBCAPS_CTRL3D | DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLVOLUME | DSBCAPS_GLOBALFOCUS | DSBCAPS_LOCDEFER | DSBCAPS_MUTE3DATMAXDISTANCE );
	} else {
		_oBufferDescription.dwFlags = ( DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLPAN | DSBCAPS_CTRLVOLUME | DSBCAPS_GLOBALFOCUS | DSBCAPS_LOCDEFER );
	}
	_oBufferDescription.dwBufferBytes = poWave->uLength;
	_oBufferDescription.lpwfxFormat   = (WAVEFORMATEX *)_WaveFormat( poWave );

	if( FAILED( _poDS->CreateSoundBuffer( &_oBufferDescription, (LPDIRECTSOUNDBUFFER *)&( poReal->poDSBuffer ), NULL ) ) ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: CreateSoundBuffer() failed !!!\n", __LINE__ );
		poReal->poDSBuffer = NULL;
		return FALSE;
	}

	if( b3D && FAILED( poReal->poDSBuffer->QueryInterface( IID_IDirectSound3DBuffer, (void **)&( poReal->poDS3DBuffer ) ) ) ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: QueryInterface() failed !!!\n", __LINE__ );
		poReal->poDS3DBuffer = NULL;
		FDX8_SAFE_RELEASE( poReal->poDSBuffer );
		return FALSE;
	}

	if( FAILED( poReal->poDSBuffer->Lock( 0, 0, &pData, &dwData, NULL, NULL, DSBLOCK_ENTIREBUFFER ) ) ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: Lock() failed !!!\n", __LINE__ );
		FDX8_SAFE_RELEASE( poReal->poDS3DBuffer );
		FDX8_SAFE_RELEASE( poReal->poDSBuffer );
		return FALSE;
	}

	FASSERT( poWave->uLength == dwData );

	fang_MemCopy( pData, _WavePcm( poWave ), poWave->uLength );

	if( FAILED( poReal->poDSBuffer->Unlock( pData, poWave->uLength, NULL, 0 ) ) ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: Unlock() failed !!!\n", __LINE__ );
		FDX8_SAFE_RELEASE( poReal->poDS3DBuffer );
		FDX8_SAFE_RELEASE( poReal->poDSBuffer );
		return FALSE;
	}

	(void)poBank;
	return TRUE;
}

// Stops the voice and lets go of its sound.
static void _VoiceRelease( _RealEmitter_t *poReal ) {
	if( _bOpenAL ) {
		if( poReal->uALSource && poReal->bALActive ) {
			FDX8AL.alSourceStop( poReal->uALSource );
			FDX8AL.alSourcei( poReal->uALSource, AL_BUFFER, 0 );
		}
		poReal->bALActive = FALSE;
		return;
	}

	if( poReal->poDSBuffer ) {
		poReal->poDSBuffer->Stop();
	}
	FDX8_SAFE_RELEASE( poReal->poDS3DBuffer );
	FDX8_SAFE_RELEASE( poReal->poDSBuffer );
}

static void _VoicePause( _RealEmitter_t *poReal ) {
	if( _bOpenAL ) {
		if( poReal->bALActive ) {
			FDX8AL.alSourcePause( poReal->uALSource );
		}
		return;
	}
	poReal->poDSBuffer->Stop();
}

// Starts the voice - from where the emitter has got to, as the Xbox does
// (fxbaudio.cpp), so a 3D sound that comes back into range picks up where it
// would be rather than at the top - or, with bResume, carries on after a pause.
static void _VoicePlay( _RealEmitter_t *poReal, const _VirtualEmitter_t *poVirtual, BOOL bResume ) {
	const FDataWvbFile_Wave_t *poWave = (const FDataWvbFile_Wave_t *)poVirtual->oWaveHandle;
	BOOL bLoop = !!( poVirtual->uProperties & _EMITTER_PROPERTIES_LOOPING );
	f32 fStartSecs = 0.0f;

	if( !bResume && ( poWave->fLengthInSeconds > 0.0f ) && ( poVirtual->fSecondsPlayed > 0.0f ) ) {
		fStartSecs = fmodf( poVirtual->fSecondsPlayed, poWave->fLengthInSeconds );
	}

	if( _bOpenAL ) {
		if( !poReal->bALActive ) {
			return;
		}
		FDX8AL.alSourcei( poReal->uALSource, AL_LOOPING, bLoop ? AL_TRUE : AL_FALSE );
		if( !bResume ) {
			FDX8AL.alSourceRewind( poReal->uALSource );
			if( fStartSecs > 0.0f ) {
				FDX8AL.alSourcef( poReal->uALSource, AL_SEC_OFFSET, fStartSecs );
			}
		}
		FDX8AL.alSourcePlay( poReal->uALSource );
		return;
	}

	if( !bResume ) {
		const FDX8Data_WaveFormatEx_t *poFormat = _WaveFormat( poWave );
		u32 uBlockAlign = poFormat->WaveFormatEx.nBlockAlign ? poFormat->WaveFormatEx.nBlockAlign : 2;
		u32 uOffset = fmath_FloatToU32( fStartSecs * (f32)poFormat->WaveFormatEx.nSamplesPerSec ) * uBlockAlign;
		poReal->poDSBuffer->SetCurrentPosition( ( uOffset < poWave->uLength ) ? uOffset : 0 );
	}
	poReal->poDSBuffer->Play( 0, 0, bLoop ? DSBPLAY_LOOPING : 0 );
}

// Volume in hundredths of a dB (0 = full, DSBVOLUME_MIN = silent).
static void _VoiceSetVolume( _RealEmitter_t *poReal, s32 nVolume ) {
	if( _bOpenAL ) {
		poReal->nALVolume = nVolume;
		if( poReal->bALActive ) {
			FDX8AL.alSourcef( poReal->uALSource, AL_GAIN, _ALGainFromVolume( nVolume ) * poReal->fALPanGain );
		}
		return;
	}
	poReal->poDSBuffer->SetVolume( nVolume );
}

static void _VoiceSetFrequency( _RealEmitter_t *poReal, const _VirtualEmitter_t *poVirtual ) {
	const FDataWvbFile_Wave_t *poWave = (const FDataWvbFile_Wave_t *)poVirtual->oWaveHandle;
	u32 uNewFreq = fmath_FloatToU32( poVirtual->fFrequencyFactor * poWave->fFreqHz );
	FMATH_CLAMP( uNewFreq, DSBFREQUENCY_MIN, DSBFREQUENCY_MAX );

	if( _bOpenAL ) {
		if( poReal->bALActive && poWave->fFreqHz > 0.0f ) {
			FDX8AL.alSourcef( poReal->uALSource, AL_PITCH, (f32)uNewFreq / poWave->fFreqHz );
		}
		return;
	}
	poReal->poDSBuffer->SetFrequency( uNewFreq );
}

// DirectSound pans by turning the far channel down 25 dB per decade of
// (1 - |pan|) (the _anVolumes table), i.e. to (1 - |pan|)^1.25 of full.
static void _VoiceSetPan( _RealEmitter_t *poReal, const _VirtualEmitter_t *poVirtual ) {
	f32 fPan = poVirtual->fPanLeftRight;
	FMATH_CLAMP( fPan, -1.0f, 1.0f );

	if( _bOpenAL ) {
		if( !poReal->bALActive || poReal->bAL3D ) {
			return;
		}

		const FDataWvbFile_Wave_t *poWave = (const FDataWvbFile_Wave_t *)poVirtual->oWaveHandle;
		BOOL bMono = ( _WaveFormat( poWave )->WaveFormatEx.nChannels == 1 );

		if( poReal->bALDirect ) {
			if( !bMono || FMATH_FABS( fPan ) < 0.001f ) {
				return;		// a stereo wave, or still centred
			}

			// First pan away from the centre: swap the stereo copy for the mono
			// wave on a positioned source, carrying on from the same sample.
			ALuint uBuffer = _ALWaveBuffer( poWave, FALSE );
			if( uBuffer == 0 ) {
				return;
			}
			ALint nState = AL_STOPPED, nOffset = 0;
			FDX8AL.alGetSourcei( poReal->uALSource, AL_SOURCE_STATE, &nState );
			FDX8AL.alGetSourcei( poReal->uALSource, AL_SAMPLE_OFFSET, &nOffset );
			FDX8AL.alSourceStop( poReal->uALSource );
			FDX8AL.alSourcei( poReal->uALSource, AL_BUFFER, (ALint)uBuffer );
			FDX8AL.alSourcei( poReal->uALSource, AL_DIRECT_CHANNELS_SOFT, AL_FALSE );
			if( fdx8openal_HasSpatialize() ) {
				FDX8AL.alSourcei( poReal->uALSource, AL_SOURCE_SPATIALIZE_SOFT, AL_TRUE );
			}
			FDX8AL.alSourcei( poReal->uALSource, AL_SAMPLE_OFFSET, nOffset );
			poReal->bALDirect = FALSE;
			if( nState == AL_PLAYING ) {
				FDX8AL.alSourcePlay( poReal->uALSource );
			} else if( nState == AL_PAUSED ) {
				FDX8AL.alSourcePlay( poReal->uALSource );
				FDX8AL.alSourcePause( poReal->uALSource );
			}
		}

		// Place it where a constant-power panner gives DirectSound's left/right
		// ratio, then make its louder side up to full as DirectSound's is.
		f32 fFar = powf( 1.0f - FMATH_FABS( fPan ), 1.25f );
		f32 fX = ( 1.0f - ( fFar * fFar ) ) / ( 1.0f + ( fFar * fFar ) );
		if( fPan < 0.0f ) {
			fX = -fX;
		}
		FDX8AL.alSource3f( poReal->uALSource, AL_POSITION, fX, 0.0f, -fmath_Sqrt( FMATH_MAX( 0.0f, 1.0f - ( fX * fX ) ) ) );
		poReal->fALPanGain = 1.0f / fmath_Sqrt( ( 1.0f + FMATH_FABS( fX ) ) * 0.5f );
		FDX8AL.alSourcef( poReal->uALSource, AL_GAIN, _ALGainFromVolume( poReal->nALVolume ) * poReal->fALPanGain );
		return;
	}

	if( 0.0f <= fPan ) {
		poReal->poDSBuffer->SetPan( - _anVolumes[ fmath_FloatToU32( _UNIQUE_FLOAT_VOL_LEVEL_INDICES * ( 1.0f - fPan ) ) ] );
	} else {
		poReal->poDSBuffer->SetPan( + _anVolumes[ fmath_FloatToU32( _UNIQUE_FLOAT_VOL_LEVEL_INDICES * ( 1.0f + fPan ) ) ] );
	}
}

// Position and velocity, both in listener space (x right, y up, z forward).
static void _VoiceSet3D( _RealEmitter_t *poReal, const CFVec3A &rPos_LS, const CFVec3A &rVel_LS, f32 fRadiusOuter ) {
	if( _bOpenAL ) {
		if( poReal->bALActive ) {
			// OpenAL looks down -z.
			FDX8AL.alSource3f( poReal->uALSource, AL_POSITION, rPos_LS.x, rPos_LS.y, -rPos_LS.z );
			FDX8AL.alSource3f( poReal->uALSource, AL_VELOCITY, rVel_LS.x, rVel_LS.y, -rVel_LS.z );
		}
		return;
	}

	if( poReal->poDS3DBuffer ) {
		_oDSEmitterAttributes.vPosition.x = rPos_LS.x;
		_oDSEmitterAttributes.vPosition.y = rPos_LS.y;
		_oDSEmitterAttributes.vPosition.z = rPos_LS.z;
		_oDSEmitterAttributes.vVelocity.x = rVel_LS.x;
		_oDSEmitterAttributes.vVelocity.y = rVel_LS.y;
		_oDSEmitterAttributes.vVelocity.z = rVel_LS.z;
		_oDSEmitterAttributes.flMaxDistance = fRadiusOuter;
		poReal->poDS3DBuffer->SetAllParameters( &_oDSEmitterAttributes, DS3D_DEFERRED );
	}
}

static void _VoiceStill( _RealEmitter_t *poReal ) {
	if( _bOpenAL ) {
		if( poReal->bALActive ) {
			FDX8AL.alSource3f( poReal->uALSource, AL_VELOCITY, 0.0f, 0.0f, 0.0f );
		}
		return;
	}
	if( poReal->poDS3DBuffer ) {
		poReal->poDS3DBuffer->SetVelocity( 0.0f, 0.0f, 0.0f, DS3D_DEFERRED );
	}
}

// Deletes every OpenAL source the voices made (the audio system is going).
static void _ALDeleteVoiceSources( _RealEmitter_t *paoReal, u32 uCount ) {
	for( u32 i = 0; i < uCount; ++i ) {
		if( paoReal[ i ].uALSource ) {
			FDX8AL.alSourceStop( paoReal[ i ].uALSource );
			FDX8AL.alSourcei( paoReal[ i ].uALSource, AL_BUFFER, 0 );
			FDX8AL.alDeleteSources( 1, &paoReal[ i ].uALSource );
			paoReal[ i ].uALSource = 0;
		}
		paoReal[ i ].bALActive = FALSE;
	}
}

// Closes whichever output faudio_Install() opened.
static void _CloseOutputDevice( void ) {
	FDX8_SAFE_RELEASE( _poDSRealListener );
	FDX8_SAFE_RELEASE( _poDS );
	if( _bOpenAL ) {
		fdx8openal_Close();
		_bOpenAL = FALSE;
	}
}

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BOOL faudio_ModuleStartup( void )
{
	FASSERT_MSG( ( ! FAudio_bModuleStarted ), "[ FAUDIO ] Error: System already started !!!" );

	FAudio_bModuleStarted   = TRUE;
	FAudio_bModuleInstalled = FALSE;

	FAudio_bMasterSfxVolChanged = FALSE;
	FAudio_bMasterMusicVolChanged = FALSE;
	FAudio_fMasterSfxUnitVol = 1.0f;
	FAudio_fMasterMusicUnitVol = 1.0f;

	return TRUE;

} // faudio_ModuleStartup

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void faudio_ModuleShutdown( void )
{
	faudio_Uninstall();

	FAudio_bModuleStarted = FALSE;

} // faudio_ModuleShutdown

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FAudio_Error_e faudio_Install( const FAudio_Init_t *poInit )
{
	FASSERT_MSG( FAudio_bModuleStarted,                                                                                  "[ FAUDIO ] Error: System not started !!!" );
	FASSERT_MSG( ( ! FAudio_bModuleInstalled ),                                                                          "[ FAUDIO ] Error: System already installed !!!" );
	FASSERT_MSG( poInit,                                                                                           "[ FAUDIO ] Error: NULL pointer !!!" );
	FASSERT_MSG( ( poInit->uMaxListeners && ( FAUDIO_MAX_LISTENERS >= poInit->uMaxListeners ) ),                   "[ FAUDIO ] Error: Invalid uMaxListeners !!!" );
	FASSERT_MSG( poInit->uMaxEmitters,                                                                             "[ FAUDIO ] Error: Invalid uMaxEmitters !!!" );
	FASSERT_MSG( poInit->uMaxStreams,                                                                              "[ FAUDIO ] Error: Invalid uMaxStreams !!!" );
	FASSERT_MSG( Fang_ConfigDefs.nAudio_MaxSoundBytes,                                                            "[ FAUDIO ] Error: Invalid uMaxSoundBytes !!!" );
	FASSERT_MSG( poInit->uMaxPriorityLevels,                                                                       "[ FAUDIO ] Error: Invalid uMaxPriorityLevels !!!" );
	FASSERT_MSG( poInit->uMaxBanks,                                                                                "[ FAUDIO ] Error: Invalid uMaxBanks !!!" );
	FASSERT_MSG( ( poInit->uPriorityLimits ? ( !! poInit->paoPriorityLimits ) : ( ! poInit->paoPriorityLimits ) ), "[ FAUDIO ] Error: Invalid priority limits !!!" );
	FASSERT_MSG( poInit->DX8ONLY_ohWnd,                                                                            "[ FAUDIO ] Error: Invalid DX8ONLY_ohWnd !!!" );
	FASSERT_MSG( poInit->DX8ONLY_ohInstance,                                                                       "[ FAUDIO ] Error: Invalid DX8ONLY_ohInstance !!!" );

	// PC port: Xbox ADPCM is decoded in-engine (see _DecodeWave), so no ACM codec is loaded.

	// PC port: OpenAL Soft unless the player picked Classic, or it won't open
	// (no soft_oal.dll, no device) - then the original DirectSound path below.
	_bOpenAL = FALSE;
	_poDS = NULL;
	_poDSRealListener = NULL;
	if( Fang_ConfigDefs.nAudio_Output != FAUDIO_OUTPUT_DIRECTSOUND ) {
		_bOpenAL = fdx8openal_Open( Fang_ConfigDefs.nAudio_Output,
									_DSOUND_REAL_EMITTERS_MAX_2D + _DSOUND_REAL_EMITTERS_MAX_3D, poInit->uMaxStreams + 4 );
	}

	if( _bOpenAL ) {
		FDX8AL.alDistanceModel( AL_NONE );		// the Xbox curve is applied as volume, see _RolloffCurveGain()
		FDX8AL.alDopplerFactor( 1.0f );
		FDX8AL.alSpeedOfSound( _AL_SPEED_OF_SOUND_FEET );
		FDX8AL.alListenerf( AL_GAIN, 1.0f );
		FDX8AL.alListener3f( AL_POSITION, 0.0f, 0.0f, 0.0f );
		FDX8AL.alListener3f( AL_VELOCITY, 0.0f, 0.0f, 0.0f );
	} else {

	////
	//
	if( FAILED( DirectSoundCreate8( NULL, &_poDS, NULL ) ) )
	{
		DEVPRINTF( "[ FAUDIO ] Error %u: DirectSoundCreate8() failed !!!\n", __LINE__ );
		return FAUDIO_ERROR;
	}

	if( FAILED( _poDS->SetCooperativeLevel( (HWND)poInit->DX8ONLY_ohWnd, DSSCL_PRIORITY ) ) )
	{
		DEVPRINTF( "[ FAUDIO ] Error %u: SetCooperativeLevel() failed !!!\n", __LINE__ );
		FDX8_SAFE_RELEASE( _poDS );
		return FAUDIO_ERROR;
	}

	LPDIRECTSOUNDBUFFER poDSBufferPrimary;

	fang_MemZero( &_oBufferDescription, sizeof( _oBufferDescription ) );
	_oBufferDescription.dwSize  = sizeof( _oBufferDescription );
	_oBufferDescription.dwFlags = ( DSBCAPS_CTRL3D | DSBCAPS_PRIMARYBUFFER );

	if( FAILED( _poDS->CreateSoundBuffer( &_oBufferDescription, &poDSBufferPrimary, NULL ) ) )
	{
		DEVPRINTF( "[ FAUDIO ] Error %u: CreateSoundBuffer() failed !!!\n", __LINE__ );
		FDX8_SAFE_RELEASE( _poDS );
		return FAUDIO_ERROR;
	}

	WAVEFORMATEX oWaveformatex;

	fang_MemZero( &oWaveformatex, sizeof( oWaveformatex ) );
	oWaveformatex.wFormatTag      = WAVE_FORMAT_PCM;
	oWaveformatex.nChannels       = 2;
	oWaveformatex.nSamplesPerSec  = 44100;
	oWaveformatex.wBitsPerSample  = 16;
	oWaveformatex.nBlockAlign     = 4;
	oWaveformatex.nAvgBytesPerSec = 176400;

	if( FAILED( poDSBufferPrimary->SetFormat( &oWaveformatex ) ) )
	{
		DEVPRINTF( "[ FAUDIO ] Error %u: SetFormat() failed !!!\n", __LINE__ );
		FDX8_SAFE_RELEASE( poDSBufferPrimary );
		FDX8_SAFE_RELEASE( _poDS );
		return FAUDIO_ERROR;
	}

	if( FAILED( poDSBufferPrimary->QueryInterface( IID_IDirectSound3DListener, (void **)&_poDSRealListener ) ) )
	{
		DEVPRINTF( "[ FAUDIO ] Error %u: SetFormat() failed !!!\n", __LINE__ );
		FDX8_SAFE_RELEASE( poDSBufferPrimary );
		FDX8_SAFE_RELEASE( _poDS );
		return FAUDIO_ERROR;
	}

	FDX8_SAFE_RELEASE( poDSBufferPrimary );
	_poDSRealListener->SetDistanceFactor( FMATH_FEET2METERS( 1.0f ), DS3D_IMMEDIATE );
	_poDSRealListener->SetRolloffFactor( DS3D_MINROLLOFFFACTOR, DS3D_IMMEDIATE );	// PC port: see _RolloffCurveGain()
	//
	////

	DEVPRINTF( "[ FAUDIO ] DirectSound, stereo.\n" );
	}	// PC port: DirectSound

	//// Register .Wvb loader.
	//
	if( ! fresload_IsRegistered( FAUDIOBANK_RESTYPE ) )
	{
		fang_MemZero( &_oLoadReg, sizeof( _oLoadReg ) );
		fres_CopyType( _oLoadReg.sResType, FAUDIOBANK_RESTYPE );
		_oLoadReg.pszFileExtension = "wvb";
		_oLoadReg.nMemType         = FRESLOAD_MEMTYPE_PERM;
		_oLoadReg.nAlignment       = 16;
		_oLoadReg.pFcnCreate       = _BankLoadCallback;
		_oLoadReg.pFcnDestroy      = _BankUnloadCallback;

		if( ! fresload_RegisterHandler( &_oLoadReg ) )
		{
			DEVPRINTF( "[ FAUDIO ] Error %u: fresload_RegisterHandler() failed !!!\n", __LINE__ );
			_CloseOutputDevice();	// PC port: DirectSound or OpenAL
			return FAUDIO_ERROR;
		}
	}
	//
	////

	//// Init static values.
	//
	_uTimeStamp                      = 10;
	_ePauseLevelEmitters              = FAUDIO_PAUSE_LEVEL_NONE;
	_fDuckingFactor                  = 1.0f;
	_fEmittersListenersWorkDelay     = 0.0f;
	_fOOEmittersListenersWorkDelay   = 0.0f;
	_bSkipEmittersListenersWorkDelay = TRUE;
	_uSoundBytes                     = 0;
	_uEmittersCreateErrors2D         = _EMITTERS_CREATE_MAX_ERRORS;
	_uEmittersCreateErrors3D         = _EMITTERS_CREATE_MAX_ERRORS;
	_uMaxVirtualListeners            = poInit->uMaxListeners;
	_uMaxVirtualEmitters             = poInit->uMaxEmitters;
	_uMaxPriorityLevels              = poInit->uMaxPriorityLevels;
	_uMaxSoundBytes                  = Fang_ConfigDefs.nAudio_MaxSoundBytes;
	_uMaxBanks                       = poInit->uMaxBanks;

	if( _MAX_TOTAL_WAVE_DATA_SIZE < _uMaxSoundBytes )
	{
		DEVPRINTF( "[ FAUDIO ] Warning %u: Clamping max sound bytes to %u.\n", __LINE__, _MAX_TOTAL_WAVE_DATA_SIZE );
		_uMaxSoundBytes = _MAX_TOTAL_WAVE_DATA_SIZE;
	}

	if( ! fworld_IsWorldCallbackFunctionRegistered( _WorldLoadAndUnloadCallback ) )
	{
		fworld_RegisterWorldCallbackFunction( _WorldLoadAndUnloadCallback );
	}
	//
	////

	//// Set default DS emitter attributes.
	//
	fang_MemZero( &_oDSEmitterAttributes, sizeof( _oDSEmitterAttributes ) );
	_oDSEmitterAttributes.dwSize             = sizeof( _oDSEmitterAttributes );
	_oDSEmitterAttributes.vPosition.x        = 0.0f;
	_oDSEmitterAttributes.vPosition.y        = 0.0f;
	_oDSEmitterAttributes.vPosition.z        = 0.0f;
	_oDSEmitterAttributes.vVelocity.x        = 0.0f;
	_oDSEmitterAttributes.vVelocity.y        = 0.0f;
	_oDSEmitterAttributes.vVelocity.z        = 0.0f;
	_oDSEmitterAttributes.dwInsideConeAngle  = DS3D_DEFAULTCONEANGLE;
	_oDSEmitterAttributes.dwOutsideConeAngle = DS3D_DEFAULTCONEANGLE;
	_oDSEmitterAttributes.vConeOrientation.x = 0.0f;
	_oDSEmitterAttributes.vConeOrientation.y = 0.0f;
	_oDSEmitterAttributes.vConeOrientation.z = 1.0f;
	_oDSEmitterAttributes.lConeOutsideVolume = DS3D_DEFAULTCONEOUTSIDEVOLUME;
	_oDSEmitterAttributes.flMinDistance      = DS3D_DEFAULTMINDISTANCE;
	_oDSEmitterAttributes.flMaxDistance      = DS3D_DEFAULTMAXDISTANCE;
	_oDSEmitterAttributes.dwMode             = DS3DMODE_HEADRELATIVE;
	//
	////

	//// Init arrays and lists.
	//
	// Virtual listeners.
	fang_MemZero( _aoVirtualListeners, sizeof( _aoVirtualListeners ) );

	// Virtual emitters.
	flinklist_InitRoot( &_oVirtualEmittersListFree, (s32)FANG_OFFSETOF( _VirtualEmitter_t, oLink ) );

	// Real emitters.
	fang_MemZero( _aoRealEmitters2D, sizeof( _aoRealEmitters2D ) );
	flinklist_InitRoot( &_oRealEmittersListFree2D, (s32)FANG_OFFSETOF( _RealEmitter_t, oLink ) );
	flinklist_InitRoot( &_oRealEmittersListActive2D, (s32)FANG_OFFSETOF( _RealEmitter_t, oLink ) );

	fang_MemZero( _aoRealEmitters3D, sizeof( _aoRealEmitters3D ) );
	flinklist_InitRoot( &_oRealEmittersListFree3D, (s32)FANG_OFFSETOF( _RealEmitter_t, oLink ) );
	flinklist_InitRoot( &_oRealEmittersListActive3D, (s32)FANG_OFFSETOF( _RealEmitter_t, oLink ) );

	// Banks.
	flinklist_InitRoot( &_oWaveBanksList, (s32)FANG_OFFSETOF( FDataWvbFile_Bank_t, oLink ) );
	//
	////

	FResFrame_t oResFrame = fres_GetFrame();

	//// Allocate memory.
	//
	_paoVirtualEmitters             = (_VirtualEmitter_t *)fres_AllocAndZero( sizeof( _VirtualEmitter_t ) * _uMaxVirtualEmitters );
	_paoVirtualEmittersListActive2D = (FLinkRoot_t *)fres_AllocAndZero( sizeof( FLinkRoot_t ) * _uMaxPriorityLevels );
	_paoVirtualEmittersListActive3D = (FLinkRoot_t *)fres_AllocAndZero( sizeof( FLinkRoot_t ) * _uMaxPriorityLevels );
	_paoRealEmittersLimits          = (_RealEmitterLimit_t *)fres_AllocAndZero( sizeof( _RealEmitterLimit_t ) * _uMaxPriorityLevels );
	if( ! ( _paoVirtualEmitters &&
			_paoVirtualEmittersListActive2D &&
			_paoVirtualEmittersListActive3D &&
			_paoRealEmittersLimits ) )
	{
		DEVPRINTF( "[ FAUDIO ] Error %u: fres_AllocAndZero() failed !!!\n", __LINE__ );
		_CloseOutputDevice();	// PC port: DirectSound or OpenAL
		fres_ReleaseFrame( oResFrame );
		return FAUDIO_ERROR;
	}
	//
	////

	u32 uIndex;

	////
	//
	for( uIndex = 0; uIndex < _uMaxPriorityLevels; ++uIndex )
	{
		flinklist_InitRoot( &( _paoVirtualEmittersListActive2D[ uIndex ] ), (s32)FANG_OFFSETOF( _VirtualEmitter_t, oLink ) );
		flinklist_InitRoot( &( _paoVirtualEmittersListActive3D[ uIndex ] ), (s32)FANG_OFFSETOF( _VirtualEmitter_t, oLink ) );

		_paoRealEmittersLimits[ uIndex ].uPlayable = FAUDIO_UNLIMITED_EMITTERS;
	}
	//
	////

	//// Init priority limits.
	//
	if( poInit->paoPriorityLimits )
	{
		FAudio_PriorityLimit_t *poPriorityLimit;

		for( uIndex = 0; uIndex < poInit->uPriorityLimits; ++uIndex )
		{
			////
			//
			poPriorityLimit = &( poInit->paoPriorityLimits[ uIndex ] );

			FASSERT_MSG( ( _uMaxPriorityLevels > poPriorityLimit->uPriorityLevel ), "[ FAUDIO ] Error: Invalid uPriorityLevel !!!" );
			//
			////

			_paoRealEmittersLimits[ poPriorityLimit->uPriorityLevel ].uPlayable = poPriorityLimit->uMaxPlayable;
		}
	}
	//
	////

	_VirtualListener_t *poVirtualListener = &( _aoVirtualListeners[ 0 ] );
	_VirtualEmitter_t *poVirtualEmitter   = &( _paoVirtualEmitters[ 0 ] );

	//// Allocate memory.
	//
	poVirtualListener->poWorldUser                = (CFWorldUser *)fnew CFWorldUser[ _uMaxVirtualListeners ];
	poVirtualListener->poXfmCurrentOrientation_WS = (CFXfm *)fnew CFXfm[ _uMaxVirtualListeners ];
	poVirtualListener->poVecPreviousPosition_WS   = (CFVec3A *)fnew CFVec3A[ _uMaxVirtualListeners ];
	poVirtualListener->poVecVelocity_WS           = (CFVec3A *)fnew CFVec3A[ _uMaxVirtualListeners ];

	poVirtualEmitter->poAudioEmitter              = (CFAudioEmitter *)fnew CFAudioEmitter[ _uMaxVirtualEmitters ];
	poVirtualEmitter->poVecCurrentPosition_WS     = (CFVec3A *)fnew CFVec3A[ _uMaxVirtualEmitters ];
	poVirtualEmitter->poVecPreviousPosition_WS    = (CFVec3A *)fnew CFVec3A[ _uMaxVirtualEmitters ];

	if( ! (	poVirtualListener->poWorldUser &&
			poVirtualListener->poXfmCurrentOrientation_WS &&
			poVirtualListener->poVecPreviousPosition_WS &&
			poVirtualListener->poVecVelocity_WS &&

			poVirtualEmitter->poAudioEmitter &&
			poVirtualEmitter->poVecCurrentPosition_WS &&
			poVirtualEmitter->poVecPreviousPosition_WS ) )
	{
		DEVPRINTF( "[ FAUDIO ] Error %u: fnew() failed !!!\n", __LINE__ );

		fdelete_array( poVirtualEmitter->poVecPreviousPosition_WS );
		fdelete_array( poVirtualEmitter->poVecCurrentPosition_WS );
		fdelete_array( poVirtualEmitter->poAudioEmitter );

		fdelete_array( poVirtualListener->poVecVelocity_WS );
		fdelete_array( poVirtualListener->poVecPreviousPosition_WS );
		fdelete_array( poVirtualListener->poXfmCurrentOrientation_WS );
		fdelete_array( poVirtualListener->poWorldUser );

		_CloseOutputDevice();	// PC port: DirectSound or OpenAL
		fres_ReleaseFrame( oResFrame );

		return FAUDIO_ERROR;
	}
	//
	////

	//// Init 1st listener.
	//
	_uActiveVirtualListeners = 1;
	poVirtualListener->poXfmCurrentOrientation_WS->Identity();
	poVirtualListener->poVecPreviousPosition_WS->Zero();
	poVirtualListener->poVecVelocity_WS->Zero();
	poVirtualListener->poWorldUser->m_nUser = FWORLD_USERTYPE_AUDIO_LISTENER;
	poVirtualListener->poWorldUser->m_pUser = poVirtualListener;
	//
	////

	//// Fix-up.
	//
	for( uIndex = 1; uIndex < _uMaxVirtualListeners; ++uIndex )
	{
		poVirtualListener                             = &( _aoVirtualListeners[ uIndex ] );
		poVirtualListener->poWorldUser                = ( _aoVirtualListeners[ 0 ].poWorldUser + uIndex );
		poVirtualListener->poXfmCurrentOrientation_WS = ( _aoVirtualListeners[ 0 ].poXfmCurrentOrientation_WS + uIndex );
		poVirtualListener->poVecPreviousPosition_WS   = ( _aoVirtualListeners[ 0 ].poVecPreviousPosition_WS + uIndex );
		poVirtualListener->poVecVelocity_WS           = ( _aoVirtualListeners[ 0 ].poVecVelocity_WS + uIndex );

		poVirtualListener->poWorldUser->m_nUser       = FWORLD_USERTYPE_AUDIO_LISTENER;
		poVirtualListener->poWorldUser->m_pUser       = poVirtualListener;
		poVirtualListener->poXfmCurrentOrientation_WS->Identity();
		poVirtualListener->poVecPreviousPosition_WS->Zero();
		poVirtualListener->poVecVelocity_WS->Zero();
	}

	//// Init virtual emitter.
	//
	poVirtualEmitter->poVecCurrentPosition_WS->Zero();
	poVirtualEmitter->poVecPreviousPosition_WS->Zero();
	poVirtualEmitter->poVecAutoPosition_WS = NULL;
	poVirtualEmitter->poAudioEmitter->m_nUser   = FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE;
	poVirtualEmitter->poAudioEmitter->m_pUser   = poVirtualEmitter;
	poVirtualEmitter->poRealEmitter				= NULL;
	poVirtualEmitter->poVirtualListenerCurrent	= NULL;
	poVirtualEmitter->poVirtualListenerPrevious	= NULL;
	poVirtualEmitter->uTimeStampCurrent			= 0;
	poVirtualEmitter->uTimeStampPrevious		= 0;
	poVirtualEmitter->oeListenerIntersection	= _LISTENER_INTERSECTION_NONE;
	poVirtualEmitter->fRadiusOuter				= 1.0f;
	poVirtualEmitter->fRadiusInner				= DS3D_DEFAULTMINDISTANCE;
	poVirtualEmitter->fVolume					= 1.0f;
	poVirtualEmitter->fVolumeDucked				= 1.0f;
	poVirtualEmitter->fRolloffGain = 1.0f;
	poVirtualEmitter->fPanLeftRight				= 0.0f;
	poVirtualEmitter->fFrequencyFactor			= 1.0f;
	poVirtualEmitter->fDopplerFactor			= 0.0f;
	poVirtualEmitter->fReverb					= 0.0f;
	poVirtualEmitter->fSecondsPlayed			= 0.0f;
	poVirtualEmitter->fSecondsToPlay			= 0.0f;
	poVirtualEmitter->uProperties 				= _EMITTER_PROPERTIES_DUCKABLE; //default to duckable
	poVirtualEmitter->uPauseLevel 				= FAUDIO_PAUSE_LEVEL_1; //default pause level
	poVirtualEmitter->uStateChanges				= _EMITTER_STATE_CHANGE_NONE;
	poVirtualEmitter->oeState					= FAUDIO_EMITTER_STATE_STOPPED;
	poVirtualEmitter->pEndOfPlayCallback		= NULL;
	//
	////

	flinklist_AddTail( &_oVirtualEmittersListFree, poVirtualEmitter );

	for( uIndex = 1; uIndex < _uMaxVirtualEmitters; ++uIndex )
	{
		poVirtualEmitter                            = &( _paoVirtualEmitters[ uIndex ] );
		poVirtualEmitter->poAudioEmitter            = ( _paoVirtualEmitters[ 0 ].poAudioEmitter + uIndex );
		poVirtualEmitter->poVecCurrentPosition_WS   = ( _paoVirtualEmitters[ 0 ].poVecCurrentPosition_WS + uIndex );
		poVirtualEmitter->poVecPreviousPosition_WS  = ( _paoVirtualEmitters[ 0 ].poVecPreviousPosition_WS + uIndex );

		//// Init virtual emitter.
		//
		poVirtualEmitter->poVecCurrentPosition_WS->Zero();
		poVirtualEmitter->poVecPreviousPosition_WS->Zero();
		poVirtualEmitter->poVecAutoPosition_WS = NULL;
		poVirtualEmitter->poAudioEmitter->m_nUser   = FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE;
		poVirtualEmitter->poAudioEmitter->m_pUser   = poVirtualEmitter;
		poVirtualEmitter->poRealEmitter				= NULL;
		poVirtualEmitter->poVirtualListenerCurrent	= NULL;
		poVirtualEmitter->poVirtualListenerPrevious	= NULL;
		poVirtualEmitter->uTimeStampCurrent			= 0;
		poVirtualEmitter->uTimeStampPrevious		= 0;
		poVirtualEmitter->oeListenerIntersection	= _LISTENER_INTERSECTION_NONE;
		poVirtualEmitter->fRadiusOuter				= 1.0f;
		poVirtualEmitter->fRadiusInner				= DS3D_DEFAULTMINDISTANCE;
		poVirtualEmitter->fVolume					= 1.0f;
		poVirtualEmitter->fVolumeDucked				= 1.0f;
		poVirtualEmitter->fRolloffGain = 1.0f;
		poVirtualEmitter->fPanLeftRight				= 0.0f;
		poVirtualEmitter->fFrequencyFactor			= 1.0f;
		poVirtualEmitter->fDopplerFactor			= 0.0f;
		poVirtualEmitter->fReverb					= 0.0f;
		poVirtualEmitter->fSecondsPlayed			= 0.0f;
		poVirtualEmitter->fSecondsToPlay			= 0.0f;
		poVirtualEmitter->uProperties 				= _EMITTER_PROPERTIES_DUCKABLE; //default to duckable
		poVirtualEmitter->uPauseLevel 				= FAUDIO_PAUSE_LEVEL_1; //default pause level
		poVirtualEmitter->uStateChanges				= _EMITTER_STATE_CHANGE_NONE;
		poVirtualEmitter->oeState					= FAUDIO_EMITTER_STATE_STOPPED;
		poVirtualEmitter->pEndOfPlayCallback		= NULL;
		//
		////

		flinklist_AddTail( &_oVirtualEmittersListFree, poVirtualEmitter );
	}
	//
	////

	//// Add to free lists.
	//
	_RealEmitter_t *poRealEmitter;

	//// 2D.
	//
	for( uIndex = 0; uIndex < _DSOUND_REAL_EMITTERS_MAX_2D; ++uIndex )
	{
		poRealEmitter = &( _aoRealEmitters2D[ uIndex ] );

		flinklist_AddTail( &_oRealEmittersListFree2D, poRealEmitter );
	}
	//
	////

	//// 3D.
	//
	for( uIndex = 0; uIndex < _DSOUND_REAL_EMITTERS_MAX_3D; ++uIndex )
	{
		poRealEmitter = &( _aoRealEmitters3D[ uIndex ] );

		flinklist_AddTail( &_oRealEmittersListFree3D, poRealEmitter );
	}
	//
	////
	//
	//// Add to free lists.

	//// Volume look-up table.
	//
	double dTempVolume;
	for( uIndex = 0; uIndex < _UNIQUE_VOLUME_LEVELS; ++uIndex )
	{
		dTempVolume = 2500.0f * log10( (double)uIndex / (double)( _UNIQUE_VOLUME_LEVELS - 1 ) );

		if( dTempVolume < DSBVOLUME_MIN )
		{
			dTempVolume = DSBVOLUME_MIN;
		}
		else if( dTempVolume > DSBVOLUME_MAX )
		{
			dTempVolume = DSBVOLUME_MAX;
		}

		_anVolumes[ uIndex ] = (s32)( dTempVolume );
	}
	//
	////

	// Streams failing to start is not fatal: sound effects still work.
	_StreamsInstall( poInit->uMaxStreams );

	FAudio_bModuleInstalled = TRUE;

	return FAUDIO_NO_ERROR;

} // faudio_Install

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void faudio_Uninstall( void )
{
	if( ! FAudio_bModuleInstalled )
	{
		return;
	}

	CFAudioEmitter::DestroyAll();
	_StreamsUninstall();

	u32 uIndex;

	////
	//
	if( fworld_IsWorldCallbackFunctionRegistered( _WorldLoadAndUnloadCallback ) )
	{
		fworld_UnregisterWorldCallbackFunction( _WorldLoadAndUnloadCallback );
	}
	//
	////

	if( _poDSRealListener ) {
		_poDSRealListener->CommitDeferredSettings();
	}
	FDX8_SAFE_RELEASE( _poDSRealListener );

	// PC port: OpenAL voices and the buffers of the banks still loaded - a later
	// install makes a new device, and these ids would mean nothing on it.
	if( _bOpenAL ) {
		_ALDeleteVoiceSources( _aoRealEmitters3D, _DSOUND_REAL_EMITTERS_MAX_3D );
		_ALDeleteVoiceSources( _aoRealEmitters2D, _DSOUND_REAL_EMITTERS_MAX_2D );

		FDataWvbFile_Bank_t *poBank = (FDataWvbFile_Bank_t *)flinklist_GetHead( &_oWaveBanksList );
		while( poBank ) {
			_ALDeleteWaveBuffers( poBank );
			poBank = (FDataWvbFile_Bank_t *)flinklist_GetNext( &_oWaveBanksList, poBank );
		}
	}

	//// Stop and release DS emitters.
	//
	// 3D.
	for( uIndex = 0; uIndex < _DSOUND_REAL_EMITTERS_MAX_3D; ++uIndex )
	{
		FDX8_SAFE_RELEASE( _aoRealEmitters3D[ uIndex ].poDS3DBuffer );
		FDX8_SAFE_RELEASE( _aoRealEmitters3D[ uIndex ].poDSBuffer );
	}

	// 2D.
	for( uIndex = 0; uIndex < _DSOUND_REAL_EMITTERS_MAX_2D; ++uIndex )
	{
		FDX8_SAFE_RELEASE( _aoRealEmitters2D[ uIndex ].poDSBuffer );
	}
	//
	////

	_CloseOutputDevice();

	//// Free memory.
	//
	_VirtualEmitter_t *poVirtualEmitter = &( _paoVirtualEmitters[ 0 ] );
	fdelete_array( poVirtualEmitter->poVecPreviousPosition_WS );
	fdelete_array( poVirtualEmitter->poVecCurrentPosition_WS );
	fdelete_array( poVirtualEmitter->poAudioEmitter );

	_VirtualListener_t *poVirtualListener = &( _aoVirtualListeners[ 0 ] );
	fdelete_array( poVirtualListener->poVecVelocity_WS );
	fdelete_array( poVirtualListener->poVecPreviousPosition_WS );
	fdelete_array( poVirtualListener->poXfmCurrentOrientation_WS );
	fdelete_array( poVirtualListener->poWorldUser );
	//
	////


	FAudio_bModuleInstalled = FALSE;

} // faudio_Uninstall

// PC port: this has no pointers, so it is the same in the file (fdisc_sound.h) and in memory.
static_assert( sizeof( FDX8Data_WaveFormatEx_t ) == sizeof( FDiscWaveFormat ), "fdisc_sound.h is wrong" );

static BOOL _BankLoadCallback( FResHandle_t hRes, void *pLoadedBase, u32 nLoadedBytes, cchar *pszResName )
{
	if( ! FAudio_bModuleInstalled )
	{
		return FALSE;
	}

	FASSERT_MSG( hRes,        "[ FAUDIO ] Error: Invalid handle !!!" );
	FASSERT_MSG( pLoadedBase, "[ FAUDIO ] Error: NULL pointer !!!" );
	FASSERT_MSG( pszResName,  "[ FAUDIO ] Error: NULL pointer !!!" );
	FASSERT_MSG( *pszResName, "[ FAUDIO ] Error: Zero length string !!!" );

	////
	//
	// PC port: the file's header has 32-bit offsets where FDataWvbFile_Bank_t has pointers.
	FDiscWaveBank oDisc;
	if( ! fdisc_ReadWaveBank( FDiscView( pLoadedBase, nLoadedBytes ), &oDisc ) )
	{
		DEVPRINTF( "[ FAUDIO ] Error %u: Invalid bank !!!\n", __LINE__ );
		return FALSE;
	}
	//
	////

	////
	//
	if( _oWaveBanksList.nCount == _uMaxBanks )
	{
		DEVPRINTF( "[ FAUDIO ] Error %u: Maximum number of banks already loaded !!!\n", __LINE__ );
		return FALSE;
	}
	//
	////

	////
	//
	u32 uWaves = oDisc.pHeader->nWaves;
	u32 uFormatDataSize = ( sizeof( FDX8Data_WaveFormatEx_t ) * uWaves );
//relevant??????
	u32 uWaveDataSize = ( oDisc.pHeader->nDataBytes - uFormatDataSize );
	//
	////

	////
	//
//relevant??????
//fmath_FloatToU32( * 3.5f (XBADPCM) or 4.0f (MSADPCM) )
	if( ( uWaveDataSize + _uSoundBytes ) > _uMaxSoundBytes )
	{
		DEVPRINTF( "[ FAUDIO ] Error %u: Bank too large for available audio memory !!!\n", __LINE__ );
		return FALSE;
	}
	//
	////

	//// Find total memory required for uncompressed audio.
	//
	FDataWvbFile_Bank_t *poBankDestination;
	FDataWvbFile_Wave_t *poWaveDestination;
	FDX8Data_WaveFormatEx_t *poWaveformatDestination;
	const FDiscWave *poWaveSource = oDisc.pWaves;
	const FDX8Data_WaveFormatEx_t *poWaveformatSource = (const FDX8Data_WaveFormatEx_t *)oDisc.pFormats;
	u32 uIndex, uSize, uTotalSize;

	uTotalSize = ( sizeof( FDataWvbFile_Bank_t ) + ( uWaves * ( sizeof( FDataWvbFile_Wave_t ) + sizeof( FDX8Data_WaveFormatEx_t ) ) ) );

	for( uIndex = 0; uIndex < uWaves; ++uIndex, ++poWaveSource, ++poWaveformatSource )
	{
		if( ! _IsDecodableFormat( poWaveformatSource ) )
		{
			DEVPRINTF( "[ FAUDIO ] Error %u: Bank '%s' wave %u has unsupported format 0x%04x (%u ch, %u bits) !!!\n", __LINE__, pszResName, uIndex,
					   poWaveformatSource->WaveFormatEx.wFormatTag, poWaveformatSource->WaveFormatEx.nChannels, poWaveformatSource->WaveFormatEx.wBitsPerSample );
			return FALSE;
		}

		uTotalSize += _DecodedByteCount( poWaveformatSource, poWaveSource->nBytes );
	}
	//
	////

	//// Allocate memory for uncompressed audio.
	//
	// PC port: plus the per-wave OpenAL buffer table (see _ALWaveBufferTable).
	poBankDestination = (FDataWvbFile_Bank_t *)fres_AlignedAlloc( uTotalSize + 3 + ( 2 * uWaves * sizeof( ALuint ) ), alignof( FDataWvbFile_Bank_t ) );
	if( ! poBankDestination )
	{
		DEVPRINTF( "[ FAUDIO ] Error %u: fres_Alloc() !!!\n", __LINE__ );
		return FALSE;
	}

	poWaveDestination       = (FDataWvbFile_Wave_t *)( poBankDestination + 1 );
	poWaveformatDestination = (FDX8Data_WaveFormatEx_t *)( poWaveDestination + uWaves );

	fang_MemZero( poBankDestination, sizeof( FDataWvbFile_Bank_t ) );
	fang_MemCopy( poBankDestination->szName, oDisc.pHeader->szName, sizeof( poBankDestination->szName ) );
	poBankDestination->uWaves = uWaves;

	// PC port: a wave has 32 bits for its bank handle in the file, and the size of a pointer in memory.
	for( uIndex = 0; uIndex < uWaves; ++uIndex )
	{
		fang_MemCopy( poWaveDestination[ uIndex ].szName, oDisc.pWaves[ uIndex ].szName, sizeof( poWaveDestination[ uIndex ].szName ) );
		poWaveDestination[ uIndex ].uLength          = oDisc.pWaves[ uIndex ].nBytes;
		poWaveDestination[ uIndex ].uOffset          = oDisc.pWaves[ uIndex ].nOffset;
		poWaveDestination[ uIndex ].oBankHandle      = FAUDIO_INVALID_HANDLE;
		poWaveDestination[ uIndex ].uIndex           = oDisc.pWaves[ uIndex ].nIndex;
		poWaveDestination[ uIndex ].fLengthInSeconds = oDisc.pWaves[ uIndex ].fSeconds;
		poWaveDestination[ uIndex ].nNumChannels     = oDisc.pWaves[ uIndex ].nChannels;
		poWaveDestination[ uIndex ].nFlags           = oDisc.pWaves[ uIndex ].nFlags;
		poWaveDestination[ uIndex ].fFreqHz          = oDisc.pWaves[ uIndex ].fHertz;
	}
	//
	////

	//// Uncompress audio.
	//
	poBankDestination->pData       = poWaveformatDestination;
	poBankDestination->uDataLength = ( uTotalSize - sizeof( FDataWvbFile_Bank_t ) - ( uWaves * sizeof( FDataWvbFile_Wave_t ) ) );
	fang_MemZero( _ALWaveBufferTable( poBankDestination ), 2 * uWaves * sizeof( ALuint ) );

	poWaveSource       = oDisc.pWaves;
	poWaveformatSource = (const FDX8Data_WaveFormatEx_t *)oDisc.pFormats;

	for( uIndex = 0; uIndex < uWaves; ++uIndex, ++poWaveSource, ++poWaveDestination, ++poWaveformatSource, ++poWaveformatDestination )
	{
		// Destination format: plain 16-bit PCM, same channels and rate.
		*poWaveformatDestination                              = *poWaveformatSource;
		poWaveformatDestination->WaveFormatEx.wFormatTag      = FDX8DATA_WAVEFORMATEX_ID_PCM;
		poWaveformatDestination->WaveFormatEx.wBitsPerSample  = 16;
		poWaveformatDestination->WaveFormatEx.nBlockAlign     = (u16)( 2 * poWaveformatSource->WaveFormatEx.nChannels );
		poWaveformatDestination->WaveFormatEx.nAvgBytesPerSec = poWaveformatSource->WaveFormatEx.nSamplesPerSec * poWaveformatDestination->WaveFormatEx.nBlockAlign;
		poWaveformatDestination->WaveFormatEx.cbSize          = 0;
		poWaveformatDestination->nSamplesPerBlock             = 0;

		uSize = _DecodedByteCount( poWaveformatSource, poWaveSource->nBytes );

		poWaveDestination->oBankHandle = (FAudio_BankHandle_t)poBankDestination;
		poWaveDestination->uLength = uSize;
		if( uIndex )
		{
			poWaveDestination->uOffset = ( ( poWaveDestination - 1 )->uOffset + ( poWaveDestination - 1 )->uLength );
		}
		else
		{
			poWaveDestination->uOffset = 0;
		}

		_DecodeWave( poWaveformatSource,
					 oDisc.pSound + poWaveSource->nOffset, poWaveSource->nBytes,
					 (s16 *)( (u8 *)poBankDestination->pData + uFormatDataSize + poWaveDestination->uOffset ), uSize );
	}
	//
	////

	////
	//
//	_uSoundBytes += uWaveDataSize;
	flinklist_AddTail( &_oWaveBanksList, poBankDestination );
	fres_SetBase( hRes, poBankDestination );
	//
	////

	return TRUE;

} // _BankLoadCallback

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

static void _BankUnloadCallback( void *pResMem )
{
	FASSERT_MSG( pResMem, "[ FAUDIO ] Error: NULL pointer !!!" );

	////
	//
	FDataWvbFile_Bank_t *poBank = (FDataWvbFile_Bank_t *)pResMem;

//	_uSoundBytes -= ( poBank->uDataLength - ( sizeof( FDX8Data_WaveFormatEx_t ) * poBank->uWaves ) );

	// kill all sounds that are currently using this bank
	_DestroyAllEmittersFromABank( (FAudio_BankHandle_t)poBank );

	// PC port: then its OpenAL buffers, which nothing is playing any more
	_ALDeleteWaveBuffers( poBank );

	flinklist_RemoveTail( &_oWaveBanksList );
	//
	////

} // _BankUnloadCallback

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

static BOOL _WorldLoadAndUnloadCallback( FWorldEvent_e oeEvent )
{
	if( ! FAudio_bModuleInstalled )
	{
		return TRUE;
	}

	u32 uIndex;

	if( FWORLD_EVENT_WORLD_POSTLOAD == oeEvent )
	{
		FLinkRoot_t *poVirtualEmittersList;
		_VirtualListener_t *poVirtualListener;
		_VirtualEmitter_t *poVirtualEmitter;

		//// Insert virtual listeners in the world.
		//
		for( uIndex = 0; uIndex < _uMaxVirtualListeners; ++uIndex )
		{
			poVirtualListener      = &( _aoVirtualListeners[ uIndex ] );
			_oTempSphere.m_Pos     = poVirtualListener->poXfmCurrentOrientation_WS->m_MtxF.m_vPos.v3;
			_oTempSphere.m_fRadius = DS3D_DEFAULTMINDISTANCE;

			poVirtualListener->poWorldUser->MoveTracker( _oTempSphere );
		}
		//
		////

		//// Insert active 3D virtual emitters in the world.
		//
		for( uIndex = 0; uIndex < _uMaxPriorityLevels; ++uIndex )
		{
			poVirtualEmittersList = &( _paoVirtualEmittersListActive3D[ uIndex ] );
			poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

			while( poVirtualEmitter )
			{
				_oTempSphere.m_Pos     = poVirtualEmitter->poVecCurrentPosition_WS->v3;
				_oTempSphere.m_fRadius = poVirtualEmitter->fRadiusOuter;
				poVirtualEmitter->poAudioEmitter->MoveTracker( _oTempSphere );
				poVirtualEmitter       = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
			}
		}
		//
		////
	}
	else if( FWORLD_EVENT_WORLD_PREDESTROY == oeEvent )
	{
		//// Remove virtual listeners in the world.
		//
		for( uIndex = 0; uIndex < _uMaxVirtualListeners; ++uIndex )
		{
			_aoVirtualListeners[ uIndex ].poWorldUser->RemoveFromWorld();
		}
		//
		////

		FLinkRoot_t *poVirtualEmittersList;
		_VirtualEmitter_t *poVirtualEmitter;

		//// Remove active 3D virtual emitters in the world.
		for( uIndex = 0; uIndex < _uMaxPriorityLevels; ++uIndex ) {
			poVirtualEmittersList = &( _paoVirtualEmittersListActive3D[ uIndex ] );
			poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

			while( poVirtualEmitter ) {
				// ALBERT WAS REMOVING THE EMITTERS FROM THE WORLD, BUT NOT KILLING THE SOUNDS, DORK.
				// MOVIE QUOTE: "THEY MOVED THE HEADSTONES, BUT DIDN'T MOVE THE BODIES" - mike
				//poVirtualEmitter->poAudioEmitter->RemoveFromWorld();
				//poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );

				// The new way removes and stops all 3d sounds when the world is unloaded, this makes sense
				poVirtualEmitter->poAudioEmitter->Destroy();
				poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );
			}
		}
	}

	return TRUE;

} // _WorldLoadAndUnloadCallback

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void faudio_Work( void )
{
	if( ! FAudio_bModuleInstalled )
	{
		return;
	}

	////
	//
	_TrackEmittersProgress( _paoVirtualEmittersListActive2D );
	_TrackEmittersProgress( _paoVirtualEmittersListActive3D );
	//
	////

	u32 uIndex;

	//// Emitters and listeners work.
	//
	_fEmittersListenersWorkDelay += FLoop_fRealPreviousLoopSecs;

	if( ( ! _bSkipEmittersListenersWorkDelay ) || ( _EMITTERS_LISTENERS_WORK_DELAY < _fEmittersListenersWorkDelay ) )
	{
		FLinkRoot_t *poVirtualEmittersList;
		_VirtualListener_t *poVirtualListener;
		_VirtualEmitter_t *poVirtualEmitter;
		s32 nList;

		////
		//
		if( FWorld_pWorld )
		{
			//// Apply virtual listeners changes (position and velocity in world).
			//
			for( uIndex = 0; uIndex < _uActiveVirtualListeners; ++uIndex )
			{
				poVirtualListener = &( _aoVirtualListeners[ uIndex ] );

				if( _LISTENER_STATE_CHANGE_ORIENTATION & poVirtualListener->uStateChange )
				{
					// Listener velocity.
					*( poVirtualListener->poVecVelocity_WS ) = poVirtualListener->poXfmCurrentOrientation_WS->m_MtxF.m_vPos;
					poVirtualListener->poVecVelocity_WS->Sub( *( poVirtualListener->poVecPreviousPosition_WS ) );

					_oTempSphere.m_Pos     = poVirtualListener->poXfmCurrentOrientation_WS->m_MtxF.m_vPos.v3;
					_oTempSphere.m_fRadius = DS3D_DEFAULTMINDISTANCE;
					poVirtualListener->poWorldUser->MoveTracker( _oTempSphere );
				}
				else
				{
					poVirtualListener->poVecVelocity_WS->Zero();
				}
			}
			//
			////

			//// Update 3D virtual emitters position in world.
			//
			for( uIndex = 0; uIndex < _uMaxPriorityLevels; ++uIndex )
			{
				poVirtualEmittersList = &( _paoVirtualEmittersListActive3D[ uIndex ] );
				poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

				while( poVirtualEmitter )
				{
					//first, update the position if the listener is in a auto update mode...
					if( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_AUTOPOSUPDATE ) {
						poVirtualEmitter->poAudioEmitter->SetPosition( poVirtualEmitter->poVecAutoPosition_WS );
					}

					if( _EMITTER_STATE_CHANGE_POSITION & poVirtualEmitter->uStateChanges )
					{
						_oTempSphere.m_Pos     = poVirtualEmitter->poVecCurrentPosition_WS->v3;
						_oTempSphere.m_fRadius = poVirtualEmitter->fRadiusOuter;
						poVirtualEmitter->poAudioEmitter->MoveTracker( _oTempSphere );
					}

					poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
				}
			}
			//
			////

			//// Listener and 3D emitter intersection.
			//
			for( nList = 0; nList < (s32)_uActiveVirtualListeners; ++nList )
			{
				_poTempVirtualListener = &( _aoVirtualListeners[ nList ] );
				_poTempVirtualListener->poWorldUser->FindIntersectingTrackers( _EmitterIntersectionCallback, FWORLD_TRACKERTYPE_USER );
			}

			// Intersection states.
			for( nList = 0; nList < (s32)_uMaxPriorityLevels; ++nList )
			{
				poVirtualEmittersList = &( _paoVirtualEmittersListActive3D[ nList ] );
				poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

				while( poVirtualEmitter )
				{
					if( ( _uTimeStamp - 2 ) > poVirtualEmitter->uTimeStampCurrent )
					{
						poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
						continue;
					}

					if( ( _uTimeStamp - 2 ) == poVirtualEmitter->uTimeStampCurrent )
					{
						poVirtualEmitter->oeListenerIntersection = _LISTENER_INTERSECTION_NONE;
					}
					else if( ( _uTimeStamp - 1 ) == poVirtualEmitter->uTimeStampCurrent )
					{
						poVirtualEmitter->oeListenerIntersection = _LISTENER_INTERSECTION_EXITED;
					}
					else if( _uTimeStamp == poVirtualEmitter->uTimeStampCurrent )
					{
						if( poVirtualEmitter->uTimeStampPrevious != ( _uTimeStamp - 1 ) )
						{
							poVirtualEmitter->oeListenerIntersection = _LISTENER_INTERSECTION_ENTERED;
						}
						else
						{
							if( poVirtualEmitter->poVirtualListenerPrevious == poVirtualEmitter->poVirtualListenerCurrent )
							{
								poVirtualEmitter->oeListenerIntersection = _LISTENER_INTERSECTION_PRESENT;
							}
							else
							{
								poVirtualEmitter->oeListenerIntersection = _LISTENER_INTERSECTION_SWITCHED;
							}
						}
					}

					poVirtualEmitter->uTimeStampPrevious        = poVirtualEmitter->uTimeStampCurrent;
					poVirtualEmitter->poVirtualListenerPrevious = poVirtualEmitter->poVirtualListenerCurrent;

					poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
				}
			}
			//
			////
		}
		//
		////

		//// Deallocate real emitters.
		//
		// 2D.
		for( nList = 0; nList < (s32)_uMaxPriorityLevels; ++nList )
		{
			poVirtualEmittersList = &( _paoVirtualEmittersListActive2D[ nList ] );
			poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

			while( poVirtualEmitter )
			{
				if( poVirtualEmitter->poRealEmitter )
				{
					if( _EMITTER_STATE_CHANGE_STOP & poVirtualEmitter->uStateChanges )
					{
						//// Stop.
						//
						_VoiceRelease( poVirtualEmitter->poRealEmitter );
						flinklist_Remove( &_oRealEmittersListActive2D, poVirtualEmitter->poRealEmitter );
						flinklist_AddTail( &_oRealEmittersListFree2D, poVirtualEmitter->poRealEmitter );
						poVirtualEmitter->poRealEmitter = NULL;
						--( _paoRealEmittersLimits[ poVirtualEmitter->uPriority ].uPlaying );
						//
						////
					}
					else if( _EMITTER_STATE_CHANGE_PAUSE & poVirtualEmitter->uStateChanges )
					{
						//// Pause.
						//

						_VoicePause( poVirtualEmitter->poRealEmitter );
/*
						FDX8_SAFE_RELEASE( poVirtualEmitter->poRealEmitter->poDSBuffer );
						flinklist_Remove( &_oRealEmittersListActive2D, poVirtualEmitter->poRealEmitter );
						flinklist_AddTail( &_oRealEmittersListFree2D, poVirtualEmitter->poRealEmitter );
						poVirtualEmitter->poRealEmitter = NULL;
						--( _paoRealEmittersLimits[ poVirtualEmitter->uPriority ].uPlaying );
*/

						poVirtualEmitter->uStateChanges = _EMITTER_STATE_CHANGE_NONE;
						//
						////
					}
				}

				poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
			}
		}

		// 3D.
		for( nList = 0; nList < (s32)_uMaxPriorityLevels; ++nList )
		{
			poVirtualEmittersList = &( _paoVirtualEmittersListActive3D[ nList ] );
			poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

			while( poVirtualEmitter )
			{
				if( poVirtualEmitter->poRealEmitter )
				{
					if( _EMITTER_STATE_CHANGE_STOP & poVirtualEmitter->uStateChanges )
					{
						//// Stop.
						//
						_VoiceRelease( poVirtualEmitter->poRealEmitter );
						flinklist_Remove( &_oRealEmittersListActive3D, poVirtualEmitter->poRealEmitter );
						flinklist_AddTail( &_oRealEmittersListFree3D, poVirtualEmitter->poRealEmitter );
						poVirtualEmitter->poRealEmitter = NULL;
						--( _paoRealEmittersLimits[ poVirtualEmitter->uPriority ].uPlaying );

						// remove the tracker from the world when you stop a 3d sound, MIKE
						poVirtualEmitter->poAudioEmitter->RemoveFromWorld();
						//
						////
					}
					else if( _EMITTER_STATE_CHANGE_PAUSE & poVirtualEmitter->uStateChanges )
					{
						//// Pause.
						//
						_VoicePause( poVirtualEmitter->poRealEmitter );
/*
						FDX8_SAFE_RELEASE( poVirtualEmitter->poRealEmitter->poDS3DBuffer );
						FDX8_SAFE_RELEASE( poVirtualEmitter->poRealEmitter->poDSBuffer );
						flinklist_Remove( &_oRealEmittersListActive3D, poVirtualEmitter->poRealEmitter );
						flinklist_AddTail( &_oRealEmittersListFree3D, poVirtualEmitter->poRealEmitter );
						poVirtualEmitter->poRealEmitter = NULL;
						--( _paoRealEmittersLimits[ poVirtualEmitter->uPriority ].uPlaying );
*/
						poVirtualEmitter->uStateChanges = _EMITTER_STATE_CHANGE_NONE;
						//
						////
					}
				}

				if( poVirtualEmitter->poRealEmitter )
				{
					if( _LISTENER_INTERSECTION_EXITED == poVirtualEmitter->oeListenerIntersection )
					{
						//// Exited intersection.
						//
						_VoiceRelease( poVirtualEmitter->poRealEmitter );
						flinklist_Remove( &_oRealEmittersListActive3D, poVirtualEmitter->poRealEmitter );
						flinklist_AddTail( &_oRealEmittersListFree3D, poVirtualEmitter->poRealEmitter );
						poVirtualEmitter->poRealEmitter = NULL;
						--( _paoRealEmittersLimits[ poVirtualEmitter->uPriority ].uPlaying );

						poVirtualEmitter->uStateChanges          = _EMITTER_STATE_CHANGE_NONE;
						poVirtualEmitter->oeListenerIntersection = _LISTENER_INTERSECTION_NONE;
						//
						////
					}
				}

				poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
			}
		}
		//
		//// Deallocate real emitters.

		FLinkRoot_t *poVirtualEmittersListCull;
		_RealEmitter_t *poRealEmitter, *poRealEmitterCull;
		_VirtualEmitter_t *poVirtualEmitterCull;
		u32 uPriority;

		//// Allocate real emitters.
		//
		// 2D.
		for( nList = ( (s32)_uMaxPriorityLevels - 1 ); 0 <= nList ; --nList )
		{
			poVirtualEmittersList = &( _paoVirtualEmittersListActive2D[ nList ] );
			poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

			while( poVirtualEmitter )
			{
				if( ( _EMITTER_STATE_CHANGE_PLAY & poVirtualEmitter->uStateChanges ) &&
					( ! poVirtualEmitter->poRealEmitter ) )
				{
					uPriority = poVirtualEmitter->uPriority;

					if( _oRealEmittersListFree2D.nCount )
					{
						if( _paoRealEmittersLimits[ uPriority ].uPlaying < _paoRealEmittersLimits[ uPriority ].uPlayable )
						{
							poRealEmitter = (_RealEmitter_t *)flinklist_RemoveHead( &_oRealEmittersListFree2D );

							// PC port: DirectSound or OpenAL, see _VoiceCreate()
							if( ! _VoiceCreate( poRealEmitter, poVirtualEmitter, FALSE ) )
							{
								flinklist_AddHead( &_oRealEmittersListFree2D, poRealEmitter );
								poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
								continue;
							}

							flinklist_AddTail( &_oRealEmittersListActive2D, poRealEmitter );
							poVirtualEmitter->poRealEmitter  = poRealEmitter;
							poVirtualEmitter->uStateChanges |= ( _EMITTER_STATE_CHANGE_PLAY | _EMITTER_STATE_CHANGE_VOLUME | _EMITTER_STATE_CHANGE_FREQUENCY | _EMITTER_STATE_CHANGE_PAN );
							++( _paoRealEmittersLimits[ uPriority ].uPlaying );
						}
					}
					else
					{
						// Culling.
						poRealEmitterCull = NULL;
						for( uIndex = 0; ( ( uIndex < uPriority ) && ( ! poRealEmitterCull ) ); ++uIndex )
						{
							// Find lower priority emitter to cull.
							if( _paoRealEmittersLimits[ uIndex ].uPlaying )
							{
								poVirtualEmittersListCull = &( _paoVirtualEmittersListActive2D[ uIndex ] );
								poVirtualEmitterCull      = (_VirtualEmitter_t *)flinklist_GetTail( poVirtualEmittersListCull );

								do
								{
									if( poVirtualEmitterCull->poRealEmitter )
									{
										poRealEmitterCull = poVirtualEmitterCull->poRealEmitter;
										break;
									}

									poVirtualEmitterCull = (_VirtualEmitter_t *)flinklist_GetPrev( poVirtualEmittersListCull, poVirtualEmitterCull );

								} while( 1 );
							}
						}

						if( ( ! poRealEmitterCull ) && _paoRealEmittersLimits[ uPriority ].uPlaying )
						{
							// Find lower volume emitter to cull.
							poVirtualEmittersListCull = &( _paoVirtualEmittersListActive2D[ uPriority ] );
							poVirtualEmitterCull      = (_VirtualEmitter_t *)flinklist_GetTail( poVirtualEmittersListCull );

							do
							{
								if( poVirtualEmitterCull == poVirtualEmitter )
								{
									break;
								}

								if( poVirtualEmitterCull->poRealEmitter )
								{
									if( poVirtualEmitterCull->fVolumeDucked < poVirtualEmitter->fVolumeDucked )
									{
										poRealEmitterCull = poVirtualEmitterCull->poRealEmitter;
									}

									break;
								}

								poVirtualEmitterCull = (_VirtualEmitter_t *)flinklist_GetPrev( poVirtualEmittersListCull, poVirtualEmitterCull );

							} while( 1 );
						}

						if( poRealEmitterCull )
						{
							_VoiceRelease( poRealEmitterCull );
							poVirtualEmitterCull->poRealEmitter = NULL;
							--( _paoRealEmittersLimits[ poVirtualEmitterCull->uPriority ].uPlaying );

							// PC port: DirectSound or OpenAL, see _VoiceCreate()
							if( ! _VoiceCreate( poRealEmitterCull, poVirtualEmitter, FALSE ) )
							{
								flinklist_Remove( &_oRealEmittersListActive2D, poRealEmitterCull );
								flinklist_AddTail( &_oRealEmittersListFree2D, poRealEmitterCull );
								poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
								continue;
							}

							poVirtualEmitter->poRealEmitter  = poRealEmitterCull;
							poVirtualEmitter->uStateChanges |= ( _EMITTER_STATE_CHANGE_PLAY | _EMITTER_STATE_CHANGE_VOLUME | _EMITTER_STATE_CHANGE_FREQUENCY | _EMITTER_STATE_CHANGE_PAN );
							++( _paoRealEmittersLimits[ poVirtualEmitter->uPriority ].uPlaying );
						}
					}
				}

				poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
			}
		}

		if( FWorld_pWorld )
		{
			// 3D.
			for( nList = ( (s32)_uMaxPriorityLevels - 1 ); 0 <= nList ; --nList )
			{
				poVirtualEmittersList = &( _paoVirtualEmittersListActive3D[ nList ] );
				poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

				while( poVirtualEmitter )
				{
					if( ( _LISTENER_INTERSECTION_ENTERED == poVirtualEmitter->oeListenerIntersection ) &&
						( FAUDIO_EMITTER_STATE_PLAYING == poVirtualEmitter->oeState ) &&
						( ! poVirtualEmitter->poRealEmitter ) )
					{
						uPriority = poVirtualEmitter->uPriority;

						if( _oRealEmittersListFree3D.nCount )
						{
							if( _paoRealEmittersLimits[ uPriority ].uPlaying < _paoRealEmittersLimits[ uPriority ].uPlayable )
							{
								poRealEmitter = (_RealEmitter_t *)flinklist_RemoveHead( &_oRealEmittersListFree3D );

								// PC port: DirectSound or OpenAL, see _VoiceCreate()
								if( ! _VoiceCreate( poRealEmitter, poVirtualEmitter, TRUE ) )
								{
									flinklist_AddHead( &_oRealEmittersListFree3D, poRealEmitter );
									poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
									continue;
								}

								flinklist_AddTail( &_oRealEmittersListActive3D, poRealEmitter );
								poVirtualEmitter->poRealEmitter  = poRealEmitter;
//								poVirtualEmitter->uStateChanges |= ( _EMITTER_STATE_CHANGE_PLAY | _EMITTER_STATE_CHANGE_VOLUME | _EMITTER_STATE_CHANGE_FREQUENCY | _EMITTER_STATE_CHANGE_POSITION | _EMITTER_STATE_CHANGE_RADIUS | _EMITTER_STATE_CHANGE_DOPPLER | _EMITTER_STATE_CHANGE_REVERB );
								poVirtualEmitter->uStateChanges |= ( _EMITTER_STATE_CHANGE_PLAY | _EMITTER_STATE_CHANGE_VOLUME | _EMITTER_STATE_CHANGE_FREQUENCY | _EMITTER_STATE_CHANGE_POSITION | _EMITTER_STATE_CHANGE_DOPPLER | _EMITTER_STATE_CHANGE_REVERB );
								++( _paoRealEmittersLimits[ uPriority ].uPlaying );
							}
						}
						else
						{
							// Culling.
							poRealEmitterCull = NULL;
							for( uIndex = 0; ( ( uIndex < uPriority ) && ( ! poRealEmitterCull ) ); ++uIndex )
							{
								// Find lower priority emitter to cull.
								if( _paoRealEmittersLimits[ uIndex ].uPlaying )
								{
									poVirtualEmittersListCull = &( _paoVirtualEmittersListActive3D[ uIndex ] );
									poVirtualEmitterCull      = (_VirtualEmitter_t *)flinklist_GetTail( poVirtualEmittersListCull );

									do
									{
										if( poVirtualEmitterCull->poRealEmitter )
										{
											poRealEmitterCull = poVirtualEmitterCull->poRealEmitter;
											break;
										}

										poVirtualEmitterCull = (_VirtualEmitter_t *)flinklist_GetPrev( poVirtualEmittersListCull, poVirtualEmitterCull );

									} while( 1 );
								}
							}

							if( ( ! poRealEmitterCull ) && _paoRealEmittersLimits[ uPriority ].uPlaying )
							{
								// Find lower volume emitter to cull.
								poVirtualEmittersListCull = &( _paoVirtualEmittersListActive3D[ uPriority ] );
								poVirtualEmitterCull      = (_VirtualEmitter_t *)flinklist_GetTail( poVirtualEmittersListCull );

								do
								{
									if( poVirtualEmitterCull == poVirtualEmitter )
									{
										break;
									}

									if( poVirtualEmitterCull->poRealEmitter )
									{
										if( poVirtualEmitterCull->fVolumeDucked < poVirtualEmitter->fVolumeDucked )
										{
											poRealEmitterCull = poVirtualEmitterCull->poRealEmitter;
										}

										break;
									}

									poVirtualEmitterCull = (_VirtualEmitter_t *)flinklist_GetPrev( poVirtualEmittersListCull, poVirtualEmitterCull );

								} while( 1 );
							}

							if( poRealEmitterCull )
							{
								_VoiceRelease( poRealEmitterCull );
								poVirtualEmitterCull->poRealEmitter = NULL;
								--( _paoRealEmittersLimits[ poVirtualEmitterCull->uPriority ].uPlaying );

								// PC port: DirectSound or OpenAL, see _VoiceCreate()
								if( ! _VoiceCreate( poRealEmitterCull, poVirtualEmitter, TRUE ) )
								{
									flinklist_Remove( &_oRealEmittersListActive3D, poRealEmitterCull );
									flinklist_AddTail( &_oRealEmittersListFree3D, poRealEmitterCull );
									poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
									continue;
								}

								poVirtualEmitter->poRealEmitter  = poRealEmitterCull;
//								poVirtualEmitter->uStateChanges |= ( _EMITTER_STATE_CHANGE_PLAY | _EMITTER_STATE_CHANGE_VOLUME | _EMITTER_STATE_CHANGE_FREQUENCY | _EMITTER_STATE_CHANGE_POSITION | _EMITTER_STATE_CHANGE_RADIUS | _EMITTER_STATE_CHANGE_DOPPLER | _EMITTER_STATE_CHANGE_REVERB );
								poVirtualEmitter->uStateChanges |= ( _EMITTER_STATE_CHANGE_PLAY | _EMITTER_STATE_CHANGE_VOLUME | _EMITTER_STATE_CHANGE_FREQUENCY | _EMITTER_STATE_CHANGE_POSITION | _EMITTER_STATE_CHANGE_DOPPLER | _EMITTER_STATE_CHANGE_REVERB );
								++( _paoRealEmittersLimits[ poVirtualEmitter->uPriority ].uPlaying );
							}
						}
					}

					poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
				}
			}
		}
		//
		//// Allocate real emitters.

		////
		//
		_ApplyRealEmittersChanges( _paoVirtualEmittersListActive2D );
		if( FWorld_pWorld )
		{
			_fOOEmittersListenersWorkDelay = ( 1.0f / _fEmittersListenersWorkDelay );
			_ApplyRealEmittersChanges( _paoVirtualEmittersListActive3D );
		}
		//
		////

		//// Invoke end-of-play callbacks.
		//
		_InvokeEmittersEndofplayCallbacks( _paoVirtualEmittersListActive2D );
		_InvokeEmittersEndofplayCallbacks( _paoVirtualEmittersListActive3D );
		//
		////

		////
		//
		for( nList = 0; nList < (s32)_uMaxPriorityLevels; ++nList )
		{
			poVirtualEmittersList = &( _paoVirtualEmittersListActive2D[ nList ] );
			poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

			while( poVirtualEmitter )
			{
				poVirtualEmitter->uStateChanges = _EMITTER_STATE_CHANGE_NONE;

				poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
			}
		}

		if( FWorld_pWorld )
		{
			//// Update previous positions of virtual listeners.
			//
			for( uIndex = 0; uIndex < _uActiveVirtualListeners; ++uIndex )
			{
				poVirtualListener = &( _aoVirtualListeners[ uIndex ] );

				if( _LISTENER_STATE_CHANGE_ORIENTATION & poVirtualListener->uStateChange )
				{
					*( poVirtualListener->poVecPreviousPosition_WS ) = poVirtualListener->poXfmCurrentOrientation_WS->m_MtxF.m_vPos;
				}

				poVirtualListener->uStateChange = _LISTENER_STATE_CHANGE_NONE;
			}
			//
			////

			//// Update previous positions of 3D virtual emitters.
			//
			for( nList = 0; nList < (s32)_uMaxPriorityLevels; ++nList )
			{
				poVirtualEmittersList = &( _paoVirtualEmittersListActive3D[ nList ] );
				poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

				while( poVirtualEmitter )
				{
					if( _EMITTER_STATE_CHANGE_POSITION & poVirtualEmitter->uStateChanges )
					{
						*( poVirtualEmitter->poVecPreviousPosition_WS ) = *( poVirtualEmitter->poVecCurrentPosition_WS );
					}

					poVirtualEmitter->uStateChanges = _EMITTER_STATE_CHANGE_NONE;

					poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
				}
			}
			//
			////

			//// Apply all deffered changes.
			//
			if( _poDSRealListener ) {
				_poDSRealListener->CommitDeferredSettings();
			}
			//
			////
		}
		//
		////

		++_uTimeStamp;
		_fEmittersListenersWorkDelay     = 0.0f;
		_bSkipEmittersListenersWorkDelay = TRUE;
	}
	//
	//// Emitters and listeners work.

	_StreamsWork();

	// reset the master volume change vars
	FAudio_bMasterSfxVolChanged = FALSE;
	FAudio_bMasterMusicVolChanged = FALSE;

} // faudio_Work

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BOOL _EmitterIntersectionCallback( CFWorldTracker *poWorldTracker, FVisVolume_t *pVolume )
{
	if( poWorldTracker->m_nUser != FWORLD_USERTYPE_AUDIO_EMITTER_3D ) {
		return TRUE;
	}

	// NOTE : RAF - Added a check to see if the sound was paused because because if we return
	// from this function without updating poVirtualEmitter->uTimeStampCurrent, then the work 
	// function will deallocate our real emitter.  We don't want that because when we unpause 
	// the sound, it will start from the begining.  It's better to fool the audio system into 
	// keeping around the emitter even though it's not currently being played.  Then when it 
	// gets un-paused, the same sound buffer will be played and it will play from the point it
	// was paused at.
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)poWorldTracker->m_pUser;
	if( ( poVirtualEmitter->oeState != FAUDIO_EMITTER_STATE_PLAYING ) && ( poVirtualEmitter->oeState != FAUDIO_EMITTER_STATE_PAUSED ) ) {
		return TRUE;
	}

	//_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)poWorldTracker->m_pUser;

	//if( ( FAUDIO_EMITTER_STATE_PLAYING != poVirtualEmitter->oeState ) ||
	//	( FWORLD_USERTYPE_AUDIO_EMITTER_3D != poWorldTracker->m_nUser ) )
	//{
	//	return TRUE;
	//}

	_oTempVec3A = _poTempVirtualListener->poXfmCurrentOrientation_WS->m_MtxF.m_vPos;
	_oTempVec3A.Sub( *( poVirtualEmitter->poVecCurrentPosition_WS ) );

	f32 fTempDistanceSq = _oTempVec3A.MagSq();

	if( _uTimeStamp != poVirtualEmitter->uTimeStampCurrent )
	{
		poVirtualEmitter->uTimeStampCurrent          = _uTimeStamp;
		poVirtualEmitter->fVirtualListenerDistanceSq = fTempDistanceSq;
		poVirtualEmitter->poVirtualListenerCurrent   = _poTempVirtualListener;
	}
	else if( fTempDistanceSq < poVirtualEmitter->fVirtualListenerDistanceSq )
	{
		poVirtualEmitter->fVirtualListenerDistanceSq = fTempDistanceSq;
		poVirtualEmitter->poVirtualListenerCurrent   = _poTempVirtualListener;
	}

	return TRUE;

} // _EmitterIntersectionCallback

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FAudio_PauseLevel_e CFAudioEmitter::SetGlobalPauseLevel( FAudio_PauseLevel_e eNewPauseLevel )
{
	if( ! FAudio_bModuleInstalled )
	{
		return eNewPauseLevel;
	}

	FAudio_PauseLevel_e eOldPauseLevel = _ePauseLevelEmitters;

	_VirtualEmitter_t *poVirtualEmitter;
	FLinkRoot_t *poVirtualEmittersList;

	//run through the list of emitters pausing and unpausing sounds based on the new
	//pause level
	for( u32 uIndex = 0; uIndex < _uMaxPriorityLevels; ++uIndex )
	{
		// 2D.
		poVirtualEmittersList = &( _paoVirtualEmittersListActive2D[ uIndex ] );
		poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

		while( poVirtualEmitter )
		{
			//check to see if we should pause or unpause this sound
			if( poVirtualEmitter->uPauseLevel <= eNewPauseLevel ) { 
				//this guy needs to be paused!
				poVirtualEmitter->poAudioEmitter->Pause( TRUE );
				poVirtualEmitter->uProperties |= _EMITTER_PROPERTIES_IGNOREINPAUSEMODE;
			} else if( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_IGNOREINPAUSEMODE ) {
				//this guy needs to be UNPAUSED!
				poVirtualEmitter->poAudioEmitter->Pause( FALSE );
				poVirtualEmitter->uProperties &= ~_EMITTER_PROPERTIES_IGNOREINPAUSEMODE;
			}
			poVirtualEmitter                     = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
		}

		// 3D.
		poVirtualEmittersList = &( _paoVirtualEmittersListActive3D[ uIndex ] );
		poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

		while( poVirtualEmitter )
		{
			if( poVirtualEmitter->uPauseLevel <= eNewPauseLevel ) { 
				//this guy needs to be paused!
				poVirtualEmitter->poAudioEmitter->Pause( TRUE );
				poVirtualEmitter->uProperties |= _EMITTER_PROPERTIES_IGNOREINPAUSEMODE;
			} else if( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_IGNOREINPAUSEMODE ) {
				//this guy needs to be UNPAUSED!
				poVirtualEmitter->poAudioEmitter->Pause( FALSE );
				poVirtualEmitter->uProperties &= ~_EMITTER_PROPERTIES_IGNOREINPAUSEMODE;
			}
			poVirtualEmitter                     = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
		}
	}

	_ePauseLevelEmitters = eNewPauseLevel;	

	return eOldPauseLevel;

} // CFAudioEmitter::PauseMode

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FAudio_PauseLevel_e CFAudioEmitter::GetGlobalPauseLevel( void )
{
	if( ! FAudio_bModuleInstalled )
	{
		return FAUDIO_PAUSE_LEVEL_NONE;
	}

	return ( _ePauseLevelEmitters );

} // CFAudioEmitter::IsPauseModeActive

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void faudio_SetPlayableLimitPerPriorityLevel( u32 uPriorityLevel, u32 uMaxPlayable )
{
	if( ! FAudio_bModuleInstalled )
	{
		return;
	}

	FASSERT_MSG( ( _uMaxPriorityLevels > uPriorityLevel ), "[ FAUDIO ] Error: Invalid uPriorityLevel !!!" );

	_paoRealEmittersLimits[ uPriorityLevel ].uPlayable = uMaxPlayable;

} // faudio_SetPlayableLimitPerPriorityLevel

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

u32 faudio_GetPlayableLimitPerPriorityLevel( u32 uPriorityLevel )
{
	if( ! FAudio_bModuleInstalled )
	{
		return 0;
	}

	FASSERT_MSG( ( _uMaxPriorityLevels > uPriorityLevel ), "[ FAUDIO ] Error: Invalid uPriorityLevel !!!" );

	return _paoRealEmittersLimits[ uPriorityLevel ].uPlayable;

} // faudio_GetPlayableLimitPerPriorityLevel

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

u32 faudio_GetBankMemoryAvailable( void )
{
	if( ! FAudio_bModuleInstalled )
	{
		return 0;
	}

	return ( _uMaxSoundBytes - _uSoundBytes );

} // faudio_GetBankMemoryAvailable

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

u32 faudio_GetBankMemoryUsed( void )
{
	if( ! FAudio_bModuleInstalled )
	{
		return 0;
	}

	return _uSoundBytes;

} // faudio_GetBankMemoryUsed

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FAudio_Error_e faudio_LoadBanks( cchar **papszNames, FAudio_BankHandle_t *paoBankHandles )
{
	if( ! FAudio_bModuleInstalled )
	{
		return FAUDIO_ERROR;
	}

	FASSERT_MSG( papszNames,        "[ FAUDIO ] Error: NULL pointer !!!" );
	FASSERT_MSG( *papszNames,       "[ FAUDIO ] Error: Zero length array !!!" );
	FASSERT_MSG( **papszNames,      "[ FAUDIO ] Error: Zero length string !!!" );
	FASSERT_MSG( paoBankHandles,    "[ FAUDIO ] Error: NULL pointer !!!" );

	cchar **pszName = papszNames;
	FAudio_BankHandle_t *poBankHandle = paoBankHandles;

	FResFrame_t oResFrame = fres_GetFrame();

	do
	{
		FASSERT_MSG( ( FAUDIO_MAX_ASSET_NAME_LENGTH >= fclib_strlen( *pszName ) ), "[ FAUDIO ] Error: Invalid bank name !!!" );

//		*poBankHandle = (FAudio_BankHandle_t)fresload_Load( FAUDIOBANK_RESTYPE, *pszName );
		*poBankHandle = faudio_LoadBank( *pszName );
		if( ! *poBankHandle )
		{
			DEVPRINTF( "[ FAUDIO ] Error %u: fresload_Load() failed !!!\n", __LINE__ );
			fres_ReleaseFrame( oResFrame );
			return FAUDIO_ERROR;
		}

		++pszName;
		++poBankHandle;

	} while( *pszName );

	return FAUDIO_NO_ERROR;

} // faudio_LoadBanks

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FAudio_BankHandle_t faudio_LoadBank( cchar *pszName )
{
	if( ! FAudio_bModuleInstalled )
	{
		return FAUDIO_INVALID_HANDLE;
	}

	FASSERT_MSG( pszName,                                                     "[ FAUDIO ] Error: NULL pointer !!!" );
	FASSERT_MSG( *pszName,                                                    "[ FAUDIO ] Error: Zero length string !!!" );
	FASSERT_MSG( ( FAUDIO_MAX_ASSET_NAME_LENGTH >= fclib_strlen( pszName ) ), "[ FAUDIO ] Error: Invalid bank name !!!" );

	FAudio_BankHandle_t oBankHandle = FAUDIO_INVALID_HANDLE;
	FResFrame_t oResFrame = fres_GetFrame();

	// Determine if we should even try and load a localized version...
	char cLanguageChar, cAudioLanguageChar;
	ffile_GetLanguageChars( &cLanguageChar, &cAudioLanguageChar );
	if( cAudioLanguageChar != 0 ) 
	{
		// Try and load a localized version of the file...
		char szLocalizedFilename[ FAUDIO_MAX_ASSET_NAME_LENGTH + 1 ];
		fclib_strcpy( szLocalizedFilename, pszName );
		
		u32 nStringLen = fclib_strlen( szLocalizedFilename );
		if( nStringLen < FAUDIO_MAX_ASSET_NAME_LENGTH )
		{
			szLocalizedFilename[ nStringLen ] = cAudioLanguageChar;
			szLocalizedFilename[ nStringLen + 1 ] = 0x00;

			// Now, try and load this filename
			oBankHandle = (FAudio_BankHandle_t)fresload_Load( FAUDIOBANK_RESTYPE, szLocalizedFilename );
		}
	}
	
	if( !oBankHandle )
	{
		// Try and load a NON-LOCALIZED version of this audio bank
		oBankHandle = (FAudio_BankHandle_t)fresload_Load( FAUDIOBANK_RESTYPE, pszName );
	}

	if( ! oBankHandle )
	{
		// We have utterly failed... error out.
		DEVPRINTF( "[ FAUDIO ] Error %u: fresload_Load() failed !!!\n", __LINE__ );
		fres_ReleaseFrame( oResFrame );
		return FAUDIO_INVALID_HANDLE;
	}

	return oBankHandle;

} // faudio_LoadBank

BOOL faudio_IsValidBankHandle( FAudio_BankHandle_t oBankHandle )
{
	if( ! FAudio_bModuleInstalled )
	{
		return FALSE;
	}

	if( ( FAUDIO_INVALID_HANDLE == oBankHandle ) || ( (uintptr_t)fres_GetFrame() > (uintptr_t)oBankHandle ) )
	{
		return FALSE;
	}

	FDataWvbFile_Bank_t *poBank = (FDataWvbFile_Bank_t *)flinklist_GetHead( &_oWaveBanksList );
	while( poBank )
	{
		if( poBank == (FDataWvbFile_Bank_t *)oBankHandle )
		{
			return TRUE;
		}

		poBank = (FDataWvbFile_Bank_t *)flinklist_GetNext( &_oWaveBanksList, poBank );
	}

	return FALSE;

} // faudio_IsValidBankHandle

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BOOL faudio_IsValidWaveHandle( FAudio_WaveHandle_t oWaveHandle )
{
	if( ! FAudio_bModuleInstalled )
	{
		return FALSE;
	}

	if( ( FAUDIO_INVALID_HANDLE == oWaveHandle ) || ( (uintptr_t)fres_GetFrame() > (uintptr_t)oWaveHandle ) )
	{
		return FALSE;
	}

	u32 uIndex;
	FDataWvbFile_Wave_t *poWave;
	FDataWvbFile_Bank_t *poBank = (FDataWvbFile_Bank_t *)flinklist_GetHead( &_oWaveBanksList );

	while( poBank )
	{
		poWave = (FDataWvbFile_Wave_t *)( (uintptr_t)poBank + sizeof( FDataWvbFile_Bank_t ) );
		for( uIndex = 0; uIndex < poBank->uWaves; ++uIndex, ++poWave )
		{
			if( poWave == (FDataWvbFile_Wave_t *)oWaveHandle )
			{
				return TRUE;
			}
		}

		poBank = (FDataWvbFile_Bank_t *)flinklist_GetNext( &_oWaveBanksList, poBank );
	}

	return FALSE;

} // faudio_IsValidWaveHandle

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void faudio_SetActiveListenerCount( u32 uCount )
{
	if( ! FAudio_bModuleInstalled )
	{
		return;
	}

	FASSERT_MSG( uCount,                              "[ FAUDIO ] Error: Invalid uCount !!!" );
	FASSERT_MSG( ( uCount <= _uMaxVirtualListeners ), "[ FAUDIO ] Error: Invalid uCount !!!" );

	_VirtualListener_t *poVirtualListener;

	_uActiveVirtualListeners = uCount;

	if( FWorld_pWorld )
	{
		_oTempSphere.m_Pos.Zero();
		_oTempSphere.m_fRadius = DS3D_DEFAULTMINDISTANCE;

		for( u32 uIndex = 0; uIndex < _uActiveVirtualListeners; ++uIndex )
		{
			poVirtualListener               = &( _aoVirtualListeners[ uIndex ] );
			poVirtualListener->uStateChange = _LISTENER_STATE_CHANGE_NONE;
			poVirtualListener->poXfmCurrentOrientation_WS->Identity();
			poVirtualListener->poVecPreviousPosition_WS->Zero();
			poVirtualListener->poVecVelocity_WS->Zero();

			poVirtualListener->poWorldUser->MoveTracker( _oTempSphere );
		}
	}
	else
	{
		for( u32 uIndex = 0; uIndex < _uActiveVirtualListeners; ++uIndex )
		{
			poVirtualListener               = &( _aoVirtualListeners[ uIndex ] );
			poVirtualListener->uStateChange = _LISTENER_STATE_CHANGE_NONE;
			poVirtualListener->poXfmCurrentOrientation_WS->Identity();
			poVirtualListener->poVecPreviousPosition_WS->Zero();
			poVirtualListener->poVecVelocity_WS->Zero();
		}
	}

} // faudio_SetActiveListenerCount

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

u32 faudio_GetActiveListenerCount( void )
{
	if( ! FAudio_bModuleInstalled )
	{
		return 0;
	}

	return _uActiveVirtualListeners;

} // faudio_GetActiveListenerCount

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void faudio_SetListenerOrientation( u32 uListenerIndex, const CFXfm *poXfmOrientation_WS )
{
	if( ! FAudio_bModuleInstalled )
	{
		return;
	}

	FASSERT_MSG( ( uListenerIndex < _uActiveVirtualListeners ), "[ FAUDIO ] Error: Invalid uCount !!!" );
	FASSERT_MSG( poXfmOrientation_WS,                           "[ FAUDIO ] Error: NULL pointer !!!" );

	_VirtualListener_t *poVirtualListener = &( _aoVirtualListeners[ uListenerIndex ] );

	const CFMtx43A *pMtx1 = &( poXfmOrientation_WS->m_MtxF );
	CFMtx43A *pMtx2 = &( poVirtualListener->poXfmCurrentOrientation_WS->m_MtxF );

	////
	//
	_oTempVec3A = pMtx1->m_vPos;
	_oTempVec3A.Sub( pMtx2->m_vPos );

	if( ( _SIGNIFICANT_DISTANCE_CHANGE_SQ < _oTempVec3A.MagSq() ) ||
		( _SIGNIFICANT_DOT_CHANGE > pMtx1->m_vFront.Dot( pMtx2->m_vFront ) ) ||
		( _SIGNIFICANT_DOT_CHANGE > pMtx1->m_vUp.Dot( pMtx2->m_vUp ) ) )
	{
		poVirtualListener->uStateChange                    |= _LISTENER_STATE_CHANGE_ORIENTATION;
		*( poVirtualListener->poXfmCurrentOrientation_WS )  = *( poXfmOrientation_WS );
	}
	//
	////

} // faudio_SetListenerOrientation

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void faudio_SetListenerOrientationAndMaintainDoppler( u32 uListenerIndex, const CFXfm *poXfmOrientation_WS )
{
	if( ! FAudio_bModuleInstalled )
	{
		return;
	}

	FASSERT_MSG( ( uListenerIndex < _uActiveVirtualListeners ), "[ FAUDIO ] Error: Invalid uCount !!!" );
	FASSERT_MSG( poXfmOrientation_WS,                           "[ FAUDIO ] Error: NULL pointer !!!" );

	_VirtualListener_t *poVirtualListener = &( _aoVirtualListeners[ uListenerIndex ] );

	const CFMtx43A *pMtx1 = &( poXfmOrientation_WS->m_MtxF );
	CFMtx43A *pMtx2 = &( poVirtualListener->poXfmCurrentOrientation_WS->m_MtxF );

	////
	//
	_oTempVec3A = pMtx1->m_vPos;
	_oTempVec3A.Sub( pMtx2->m_vPos );

	if( ( _SIGNIFICANT_DISTANCE_CHANGE_SQ < _oTempVec3A.MagSq() ) ||
		( _SIGNIFICANT_DOT_CHANGE > pMtx1->m_vFront.Dot( pMtx2->m_vFront ) ) ||
		( _SIGNIFICANT_DOT_CHANGE > pMtx1->m_vUp.Dot( pMtx2->m_vUp ) ) )
	{
		poVirtualListener->uStateChange |= _LISTENER_STATE_CHANGE_ORIENTATION;

		_oTempVec3A_Velocity = poVirtualListener->poXfmCurrentOrientation_WS->m_MtxF.m_vPos;
		_oTempVec3A_Velocity.Sub( *( poVirtualListener->poVecPreviousPosition_WS ) );
		_oTempVec3A = poXfmOrientation_WS->m_MtxF.m_vPos;
		_oTempVec3A.Sub( _oTempVec3A_Velocity );

		*( poVirtualListener->poVecPreviousPosition_WS )   = _oTempVec3A;
		*( poVirtualListener->poXfmCurrentOrientation_WS ) = *( poXfmOrientation_WS );
	}
	//
	////

} // faudio_SetListenerOrientationAndMaintainDoppler

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

CFAudioEmitter *CFAudioEmitter::Create2D( FAudio_WaveHandle_t oWaveHandle, u8 uPriority /* = FAudio_EmitterDefaultPriorityLevel */, CFAudioEmitter **ppUserAudioEmitter )
{
	if( ! FAudio_bModuleInstalled )
	{
		return NULL;
	}

	if( ! oWaveHandle )
	{
		if( _uEmittersCreateErrors2D )
		{
			DEVPRINTF( "[ FAUDIO ] Error %u: CFAudioEmitter::Create2D() failed !!!\n", __LINE__ );
			--_uEmittersCreateErrors2D;
			if( ! _uEmittersCreateErrors2D )
			{
				DEVPRINTF( "[ FAUDIO ] Warning %u: The previous error will not be issued anymore !!!\n", __LINE__ );
			}
		}
		return NULL;
	}

//	FASSERT_MSG( faudio_IsValidWaveHandle( oWaveHandle ), "[ FAUDIO ] Error: Invalid handle !!!" );
	FASSERT_MSG( ( _uMaxPriorityLevels > uPriority ),     "[ FAUDIO ] Error: Invalid uPriority !!!" );

	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)flinklist_RemoveHead( &_oVirtualEmittersListFree );
	if( poVirtualEmitter )
	{
		poVirtualEmitter->oWaveHandle                  = oWaveHandle;
		poVirtualEmitter->ppUserAudioEmitter           = ppUserAudioEmitter;
		poVirtualEmitter->uPriority                    = uPriority;
		poVirtualEmitter->fVolume                      = 1.0f;
		poVirtualEmitter->fVolumeDucked                = 1.0f;
		poVirtualEmitter->fRolloffGain = 1.0f;
		poVirtualEmitter->fPanLeftRight                = 0.0f;
		poVirtualEmitter->fFrequencyFactor             = 1.0f;
		poVirtualEmitter->fDopplerFactor               = 0.0f;
		poVirtualEmitter->fReverb                      = 0.0f;
		poVirtualEmitter->fSecondsPlayed               = 0.0f;
		poVirtualEmitter->fSecondsToPlay               = 0.0f;
		poVirtualEmitter->uProperties                  = _EMITTER_PROPERTIES_DUCKABLE;
		poVirtualEmitter->uPauseLevel				   = FAUDIO_PAUSE_LEVEL_1; //default pause level
		poVirtualEmitter->uStateChanges                = _EMITTER_STATE_CHANGE_NONE;
		poVirtualEmitter->oeState                      = FAUDIO_EMITTER_STATE_STOPPED;
		poVirtualEmitter->pEndOfPlayCallback           = NULL;
		poVirtualEmitter->poVirtualListenerCurrent     = NULL;
		poVirtualEmitter->poAudioEmitter->m_nUser      = FWORLD_USERTYPE_AUDIO_EMITTER_2D;
		poVirtualEmitter->paoVirtualEmittersListActive = &( _paoVirtualEmittersListActive2D[ uPriority ] ); // Optimization.

		if( ppUserAudioEmitter ) {
			*ppUserAudioEmitter = poVirtualEmitter->poAudioEmitter;
		}

		flinklist_AddTail( poVirtualEmitter->paoVirtualEmittersListActive, poVirtualEmitter );

		return poVirtualEmitter->poAudioEmitter;
	}
	else
	{
		_ReportEmitterPoolExhausted( "CFAudioEmitter::Create2D()" );	// PC port: say what is holding them

		if( _uEmittersCreateErrors2D )
		{
			DEVPRINTF( "[ FAUDIO ] Error %u: CFAudioEmitter::Create2D() failed !!!\n", __LINE__ );
			--_uEmittersCreateErrors2D;
			if( ! _uEmittersCreateErrors2D )
			{
				DEVPRINTF( "[ FAUDIO ] Warning %u: The previous error will not be issued anymore !!!\n", __LINE__ );
			}
		}
		return NULL;
	}

} // CFAudioEmitter::Create2D

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

CFAudioEmitter *CFAudioEmitter::Create3D( FAudio_WaveHandle_t oWaveHandle, u8 uPriority /* = FAudio_EmitterDefaultPriorityLevel */, const CFVec3A *poVecPosition_WS /* = NULL */, f32 fRadiusOuter /* = FAUDIO_MIN_RADIUS */, BOOL bAutoUpdatePosition /* = FALSE */, CFAudioEmitter **ppUserAudioEmitter )
{
	if( ! FAudio_bModuleInstalled )
	{
		return NULL;
	}

	if( ! oWaveHandle )
	{
		if( _uEmittersCreateErrors3D )
		{
			DEVPRINTF( "[ FAUDIO ] Error %u: CFAudioEmitter::Create3D() failed !!!\n", __LINE__ );
			--_uEmittersCreateErrors3D;
			if( ! _uEmittersCreateErrors3D )
			{
				DEVPRINTF( "[ FAUDIO ] Warning %u: The previous error will not be issued anymore !!!\n", __LINE__ );
			}
		}
		return NULL;
	}

//	FASSERT_MSG( faudio_IsValidWaveHandle( oWaveHandle ), "[ FAUDIO ] Error: Invalid handle !!!" );
	FASSERT_MSG( ( _uMaxPriorityLevels > uPriority ),     "[ FAUDIO ] Error: Invalid uPriority !!!" );
	FASSERT_MSG( ( DS3D_DEFAULTMINDISTANCE <= fRadiusOuter ),   "[ FAUDIO ] Error: Invalid fRadiusOuter !!!" );

	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)flinklist_RemoveHead( &_oVirtualEmittersListFree );
	if( poVirtualEmitter )
	{
		poVirtualEmitter->oWaveHandle                  = oWaveHandle;
		poVirtualEmitter->ppUserAudioEmitter           = ppUserAudioEmitter;
		poVirtualEmitter->uPriority                    = uPriority;
		poVirtualEmitter->uProperties				  |= _EMITTER_PROPERTIES_3D;
		poVirtualEmitter->fVolume                      = 1.0f;
		poVirtualEmitter->fVolumeDucked                = 1.0f;
		poVirtualEmitter->fRolloffGain = 1.0f;
		poVirtualEmitter->fPanLeftRight                = 0.0f;
		poVirtualEmitter->fFrequencyFactor             = 1.0f;
		poVirtualEmitter->fDopplerFactor               = 0.0f;
		poVirtualEmitter->fReverb                      = 0.0f;
		poVirtualEmitter->fSecondsPlayed               = 0.0f;
		poVirtualEmitter->fSecondsToPlay               = 0.0f;
		poVirtualEmitter->uProperties				   = ( _EMITTER_PROPERTIES_3D | _EMITTER_PROPERTIES_DUCKABLE );
		if( bAutoUpdatePosition ) {
			poVirtualEmitter->uProperties			  |= _EMITTER_PROPERTIES_AUTOPOSUPDATE;
		}             
		poVirtualEmitter->uPauseLevel 				   = FAUDIO_PAUSE_LEVEL_1; //default pause level
		poVirtualEmitter->uStateChanges                = _EMITTER_STATE_CHANGE_NONE;
		poVirtualEmitter->oeState                      = FAUDIO_EMITTER_STATE_STOPPED;
		poVirtualEmitter->pEndOfPlayCallback           = NULL;
		poVirtualEmitter->poVirtualListenerCurrent     = NULL;
		poVirtualEmitter->fRadiusOuter                 = fRadiusOuter;
		poVirtualEmitter->fRadiusInner                 = DS3D_DEFAULTMINDISTANCE;
		poVirtualEmitter->poAudioEmitter->m_nUser      = FWORLD_USERTYPE_AUDIO_EMITTER_3D;
		poVirtualEmitter->paoVirtualEmittersListActive = &( _paoVirtualEmittersListActive3D[ uPriority ] ); // Optimization.

		if( poVecPosition_WS )
		{
			*( poVirtualEmitter->poVecPreviousPosition_WS ) = *( poVirtualEmitter->poVecCurrentPosition_WS ) = *( poVecPosition_WS );
			if( bAutoUpdatePosition ) {
				poVirtualEmitter->poVecAutoPosition_WS = poVecPosition_WS;
			}
		}
		else
		{
			FASSERT( !bAutoUpdatePosition ); //Doesn't make sense to get autoupdate and not pass in a ws pointer
			poVirtualEmitter->poVecAutoPosition_WS = poVirtualEmitter->poVecCurrentPosition_WS;
			poVirtualEmitter->poVecPreviousPosition_WS->Zero();
			poVirtualEmitter->poVecCurrentPosition_WS->Zero();
		}

		//// Insert 3D virtual emitters in the world.
		//
		if( FWorld_pWorld )
		{
			_oTempSphere.m_Pos     = poVirtualEmitter->poVecCurrentPosition_WS->v3;
			_oTempSphere.m_fRadius = poVirtualEmitter->fRadiusOuter;
			poVirtualEmitter->poAudioEmitter->MoveTracker( _oTempSphere );
		}
		//
		////

		if( ppUserAudioEmitter ) {
			*ppUserAudioEmitter = poVirtualEmitter->poAudioEmitter;
		}

		flinklist_AddTail( poVirtualEmitter->paoVirtualEmittersListActive, poVirtualEmitter );

		return poVirtualEmitter->poAudioEmitter;
	}
	else
	{
		_ReportEmitterPoolExhausted( "CFAudioEmitter::Create3D()" );	// PC port: say what is holding them

		if( _uEmittersCreateErrors3D )
		{
			DEVPRINTF( "[ FAUDIO ] Error %u: CFAudioEmitter::Create3D() failed !!!\n", __LINE__ );
			--_uEmittersCreateErrors3D;
			if( ! _uEmittersCreateErrors3D )
			{
				DEVPRINTF( "[ FAUDIO ] Warning %u: The previous error will not be issued anymore !!!\n", __LINE__ );
			}
		}
		return NULL;
	}

} // CFAudioEmitter::Create3D

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::Destroy( void )
{
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	if (!poVirtualEmitter) return;

	if( poVirtualEmitter->ppUserAudioEmitter ) {
		*poVirtualEmitter->ppUserAudioEmitter = NULL;
		poVirtualEmitter->ppUserAudioEmitter = NULL;
	}

	if( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE == poVirtualEmitter->poAudioEmitter->m_nUser )
	{
		return;
	}

	poVirtualEmitter->poAudioEmitter->m_nUser = FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE;

	if( poVirtualEmitter->poRealEmitter )
	{
		if( FAUDIO_EMITTER_STATE_PLAYING == poVirtualEmitter->oeState )
		{
			if( poVirtualEmitter->pEndOfPlayCallback )
			{
				poVirtualEmitter->pEndOfPlayCallback( poVirtualEmitter->poAudioEmitter );
			}
		}

		// PC port: whatever the state. This used to happen only for a playing
		// sound, so destroying a paused one left its DirectSound buffer and its
		// count in uPlaying behind (the slot went back to the free list anyway).
		_VoiceRelease( poVirtualEmitter->poRealEmitter );
		--( _paoRealEmittersLimits[ poVirtualEmitter->uPriority ].uPlaying );

		if( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_3D )
		{
			flinklist_Remove( &( _oRealEmittersListActive3D ), poVirtualEmitter->poRealEmitter );
			flinklist_AddTail( &( _oRealEmittersListFree3D ), poVirtualEmitter->poRealEmitter );

			//// Remove 3D virtual emitters in the world.
			//
			poVirtualEmitter->poAudioEmitter->RemoveFromWorld();
			//
			////
		}
		else
		{
			flinklist_Remove( &( _oRealEmittersListActive2D ), poVirtualEmitter->poRealEmitter );
			flinklist_AddTail( &( _oRealEmittersListFree2D ), poVirtualEmitter->poRealEmitter );
		}

		poVirtualEmitter->poRealEmitter = NULL;
	}

	flinklist_Remove( poVirtualEmitter->paoVirtualEmittersListActive, poVirtualEmitter );
	flinklist_AddTail( &_oVirtualEmittersListFree, poVirtualEmitter );

} // CFAudioEmitter::Destroy

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::DestroyAll( void )
{
	if( ! FAudio_bModuleInstalled )
	{
		return;
	}

	_VirtualEmitter_t *poVirtualEmitter;
	FLinkRoot_t *poVirtualEmittersList;

	for( u32 uIndex = 0; uIndex < _uMaxPriorityLevels; ++uIndex )
	{
		// 2D.
		poVirtualEmittersList = &( _paoVirtualEmittersListActive2D[ uIndex ] );

		while( poVirtualEmittersList->nCount )
		{
			poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

			if( poVirtualEmitter ) {
				poVirtualEmitter->poAudioEmitter->Destroy();
			} else {
				DEVPRINTF( "fdx8audio() : The 2d emitter linklist is corupt, re-initing the link root, count = %d.\n", poVirtualEmittersList->nCount );
				flinklist_InitRoot( &( _paoVirtualEmittersListActive2D[ uIndex ] ), (s32)FANG_OFFSETOF( _VirtualEmitter_t, oLink ) );
				break;
			}
		}

		// 3D.
		poVirtualEmittersList = &( _paoVirtualEmittersListActive3D[ uIndex ] );

		while( poVirtualEmittersList->nCount )
		{
			poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

			if( poVirtualEmitter ) {
				poVirtualEmitter->poAudioEmitter->Destroy();
			} else {
				DEVPRINTF( "fdx8audio() : The 3d emitter linklist is corupt, re-initing the link root, count = %d.\n", poVirtualEmittersList->nCount );
				flinklist_InitRoot( &( _paoVirtualEmittersListActive3D[ uIndex ] ), (s32)FANG_OFFSETOF( _VirtualEmitter_t, oLink ) );
				break;
			}
		}
	}

} // CFAudioEmitter::DestroyAll

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::SetPosition( const CFVec3A *poVecPosition_WS )
{
	FASSERT_MSG( FAudio_bModuleInstalled,                                  "[ FAUDIO ] Error: System not installed !!!" );
	FASSERT_MSG( poVecPosition_WS,                                   "[ FAUDIO ] Error: NULL pointer !!!" );
	FASSERT_MSG( ((_VirtualEmitter_t *)m_pUser)->uProperties & _EMITTER_PROPERTIES_3D, "[ FAUDIO ] Error: Illegal call !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	if( ( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_AUTOPOSUPDATE ) && 
	    ( poVirtualEmitter->poVecAutoPosition_WS != poVecPosition_WS ) ) {
		//update the autopos pointer to this one...
		poVirtualEmitter->poVecAutoPosition_WS = poVecPosition_WS;
	}

	////
	//
	_oTempVec3A = *poVecPosition_WS;
	_oTempVec3A.Sub( *( poVirtualEmitter->poVecCurrentPosition_WS ) );

	if( _SIGNIFICANT_DISTANCE_CHANGE_SQ < _oTempVec3A.MagSq() )
	{
		poVirtualEmitter->uStateChanges                |= _EMITTER_STATE_CHANGE_POSITION;
		*( poVirtualEmitter->poVecCurrentPosition_WS )  = *poVecPosition_WS;
	}
	//
	////

} // CFAudioEmitter::SetPosition

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::SetPositionAndMaintainDoppler( const CFVec3A *poVecPosition_WS )
{
	FASSERT_MSG( FAudio_bModuleInstalled,                                  "[ FAUDIO ] Error: System not installed !!!" );
	FASSERT_MSG( poVecPosition_WS,                                   "[ FAUDIO ] Error: NULL pointer !!!" );
	FASSERT_MSG( ((_VirtualEmitter_t *)m_pUser)->uProperties & _EMITTER_PROPERTIES_3D, "[ FAUDIO ] Error: Illegal call !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	if( ( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_AUTOPOSUPDATE ) && 
	    ( poVirtualEmitter->poVecAutoPosition_WS != poVecPosition_WS ) ) {
		//update the autopos pointer to this one...
		poVirtualEmitter->poVecAutoPosition_WS = poVecPosition_WS;
	}

	////
	//
	_oTempVec3A = *poVecPosition_WS;
	_oTempVec3A.Sub( *( poVirtualEmitter->poVecCurrentPosition_WS ) );

	if( _SIGNIFICANT_DISTANCE_CHANGE_SQ < _oTempVec3A.MagSq() )
	{
		poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_POSITION;

		_oTempVec3A_Velocity = *( poVirtualEmitter->poVecCurrentPosition_WS );
		_oTempVec3A_Velocity.Sub( *( poVirtualEmitter->poVecPreviousPosition_WS ) );
		_oTempVec3A = *( poVecPosition_WS );
		_oTempVec3A.Sub( _oTempVec3A_Velocity );

		*( poVirtualEmitter->poVecPreviousPosition_WS ) = _oTempVec3A;
		*( poVirtualEmitter->poVecCurrentPosition_WS )  = *( poVecPosition_WS );
	}

} // CFAudioEmitter::SetPositionAndMaintainDoppler

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::SetRadius( f32 fRadiusOuter, f32 fRadiusInner /* = DS3D_DEFAULTMINDISTANCE */ )
{
	FASSERT_MSG( FAudio_bModuleInstalled,                                  "[ FAUDIO ] Error: System not installed !!!" );
	FASSERT_MSG( ((_VirtualEmitter_t *)m_pUser)->uProperties & _EMITTER_PROPERTIES_3D, "[ FAUDIO ] Error: Illegal call !!!" );
	FASSERT_MSG( ( fRadiusInner <= fRadiusOuter ),                   "[ FAUDIO ] Error: Invalid fRadiusOuter !!!" );
	FASSERT_MSG( ( DS3D_DEFAULTMINDISTANCE <= fRadiusInner ),              "[ FAUDIO ] Error: Invalid fRadiusInner !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	////
	//
	f32 fTemp1 = ( poVirtualEmitter->fRadiusOuter - fRadiusOuter );
	fTemp1 = ( fTemp1 * fTemp1 );
/*
	f32 fTemp2 = ( poVirtualEmitter->fRadiusInner - fRadiusInner );
	fTemp2 = ( fTemp2 * fTemp2 );

	if( ( _SIGNIFICANT_DISTANCE_CHANGE_SQ < fTemp1 ) ||
		( _SIGNIFICANT_DISTANCE_CHANGE_SQ < fTemp2 ) )
*/
	if( _SIGNIFICANT_DISTANCE_CHANGE_SQ < fTemp1 )
	{
//		poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_RADIUS;
		poVirtualEmitter->fRadiusOuter   = fRadiusOuter;
//		poVirtualEmitter->fRadiusInner   = fRadiusInner;
	}
	//
	////

} // CFAudioEmitter::SetRadius

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::SetVolume( f32 fVolume )
{
	FASSERT_MSG( FAudio_bModuleInstalled,              "[ FAUDIO ] Error: System not installed !!!" );
	FASSERT_MSG( FMATH_IS_UNIT_FLOAT( fVolume ), "[ FAUDIO ] Error: Invalid fVolume !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );

#if !FANG_PRODUCTION_BUILD
	FASSERT(flinklist_IsLinkInList(poVirtualEmitter->paoVirtualEmittersListActive, flinklist_GetLinkPointer(poVirtualEmitter->paoVirtualEmittersListActive, poVirtualEmitter)));
#endif

	// PC port: removed the PC build's "attenuate 2D sounds, which are much louder
	// than 3D" x0.1 hack; 3D sounds now follow the Xbox rolloff curve instead
	// (see _RolloffCurveGain()), and the Xbox never scaled 2D sounds.
	//
	////

	////
	//
	f32 fTemp = ( fVolume - poVirtualEmitter->fVolume );
	BOOL bVolumeIncreased = ( fTemp >= 0.0f ) ? TRUE : FALSE;

	fTemp = ( fTemp * fTemp );
	if( ( ! ( ( _EMITTER_STATE_CHANGE_DUCKABLE | _EMITTER_STATE_CHANGE_DUCKING ) & poVirtualEmitter->uStateChanges ) ) && // Ducking state change.
		( _SIGNIFICANT_VOLUME_CHANGE_SQ > fTemp ) )
	{
		// Indistinguishable difference.
		return;
	}
	//
	////

	////
	//
	poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_VOLUME;
	poVirtualEmitter->fVolume        = fVolume;
	if( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_DUCKABLE )
	{
		poVirtualEmitter->fVolumeDucked = fVolume * _fDuckingFactor;
	}
	else
	{
		poVirtualEmitter->fVolumeDucked = fVolume;
	}
	//
	////

	//// Nothing to sort.
	//
	if( 1 == poVirtualEmitter->paoVirtualEmittersListActive->nCount )
	{
		poVirtualEmitter->uStateChanges &= ( ~ ( _EMITTER_STATE_CHANGE_DUCKABLE | _EMITTER_STATE_CHANGE_DUCKING ) );
		return;
	}

	if( _EMITTER_STATE_CHANGE_DUCKING & poVirtualEmitter->uStateChanges )
	{
		poVirtualEmitter->uStateChanges &= ( ~ ( _EMITTER_STATE_CHANGE_DUCKABLE | _EMITTER_STATE_CHANGE_DUCKING ) );
		return;
	}
	//
	////

	//// Keep list in volume order.
	//
	_VirtualEmitter_t *poVirtualEmitterIterator;
	fTemp = poVirtualEmitter->fVolumeDucked;
	FLinkRoot_t *poList = poVirtualEmitter->paoVirtualEmittersListActive;

	if( bVolumeIncreased )
	{
		// Look to move this element to the left.
		poVirtualEmitterIterator = (_VirtualEmitter_t *)flinklist_GetPrev( poList, poVirtualEmitter );
		flinklist_Remove( poList, poVirtualEmitter );

		while( poVirtualEmitterIterator )
		{
			// See if our volume is less than the previous one.
			if( poVirtualEmitterIterator->fVolumeDucked >= fTemp )
			{
				break;
			}

			// Get the next item to the left.
			poVirtualEmitterIterator = (_VirtualEmitter_t *)flinklist_GetPrev( poList, poVirtualEmitterIterator );
		}

		// Insert after poVirtualEmitterIterator.
		if( poVirtualEmitterIterator )
		{
			flinklist_AddAfter( poList, poVirtualEmitterIterator, poVirtualEmitter );
		}
		else
		{
			flinklist_AddHead( poList, poVirtualEmitter );
		}
	}
	else
	{
		// Look to move this element to the right.
		poVirtualEmitterIterator = (_VirtualEmitter_t *)flinklist_GetNext( poList, poVirtualEmitter );
		flinklist_Remove( poList, poVirtualEmitter );

		while( poVirtualEmitterIterator )
		{
			// See if our volume is greater than the previous one.
			if( poVirtualEmitterIterator->fVolumeDucked <= fTemp )
			{
				break;
			}

			// Get the next item to the right.
			poVirtualEmitterIterator = (_VirtualEmitter_t *)flinklist_GetNext( poList, poVirtualEmitterIterator );
		}

		// Insert before poVirtualEmitterIterator.
		if( poVirtualEmitterIterator )
		{
			flinklist_AddBefore( poList, poVirtualEmitterIterator, poVirtualEmitter );
		}
		else
		{
			flinklist_AddTail( poList, poVirtualEmitter );
		}
	}
	//
	////

} // CFAudioEmitter::SetVolume

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::SetPan( f32 fPanLeftRight )
{
	FASSERT_MSG( FAudio_bModuleInstalled,                                        "[ FAUDIO ] Error: System not installed !!!" );
	FASSERT_MSG( ( ! (((_VirtualEmitter_t *)m_pUser)->uProperties & _EMITTER_PROPERTIES_3D) ), "[ FAUDIO ] Error: Illegal call !!!" );
	FASSERT_MSG( FMATH_IS_BIPOLAR_UNIT_FLOAT( fPanLeftRight ),             "[ FAUDIO ] Error: Invalid fPanLeftRight !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	////
	//
	f32 fTemp = ( poVirtualEmitter->fPanLeftRight - fPanLeftRight );
	fTemp = ( fTemp * fTemp );

	if( _SIGNIFICANT_VOLUME_CHANGE_SQ < fTemp )
	{
		poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_PAN;
		poVirtualEmitter->fPanLeftRight  = fPanLeftRight;
	}
	//
	////

} // CFAudioEmitter::SetPan

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::SetEndOfPlayCallback( FAudio_EmitterEndOfPlayCallback_t *pEndOfPlayCallback )
{
	FASSERT_MSG( FAudio_bModuleInstalled,  "[ FAUDIO ] Error: System not installed !!!" );
	FASSERT_MSG( pEndOfPlayCallback, "[ FAUDIO ] Error: NULL pointer !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	poVirtualEmitter->pEndOfPlayCallback = pEndOfPlayCallback;

} // CFAudioEmitter::SetEndOfPlayCallback

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::SetFrequencyFactor( f32 fFrequencyFactor )
{
	FASSERT_MSG( FAudio_bModuleInstalled,            "[ FAUDIO ] Error: System not installed !!!" );
	FASSERT_MSG( ( 0.0f <= fFrequencyFactor ), "[ FAUDIO ] Error: Invalid fFrequencyFactor !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	////
	//
	f32 fTemp = ( poVirtualEmitter->fFrequencyFactor - fFrequencyFactor );
	fTemp = ( fTemp * fTemp );

	if( _SIGNIFICANT_FACTOR_CHANGE_SQ < fTemp )
	{
		poVirtualEmitter->uStateChanges    |= _EMITTER_STATE_CHANGE_FREQUENCY;
		poVirtualEmitter->fFrequencyFactor  = fFrequencyFactor;
	}
	//
	////

} // CFAudioEmitter::SetFrequencyFactor

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::SetDopplerFactor( f32 fDopplerFactor )
{
	FASSERT_MSG( FAudio_bModuleInstalled,                                  "[ FAUDIO ] Error: System not installed !!!" );
	FASSERT_MSG( ((_VirtualEmitter_t *)m_pUser)->uProperties & _EMITTER_PROPERTIES_3D, "[ FAUDIO ] Error: Illegal call !!!" );
	FASSERT_MSG( ( 0.0f <= fDopplerFactor ),                         "[ FAUDIO ] Error: Invalid fDopplerFactor !!!" );
	FASSERT_MSG( ( 10.0f >= fDopplerFactor ),                        "[ FAUDIO ] Error: Invalid fDopplerFactor !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	////
	//
	f32 fTemp = ( poVirtualEmitter->fDopplerFactor - fDopplerFactor );
	fTemp = ( fTemp * fTemp );

	if( _SIGNIFICANT_FACTOR_CHANGE_SQ < fTemp )
	{
		poVirtualEmitter->uStateChanges  |= _EMITTER_STATE_CHANGE_DOPPLER;
		poVirtualEmitter->fDopplerFactor  = fDopplerFactor;
	}
	//
	////

} // CFAudioEmitter::SetDopplerFactor

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::SetReverb( f32 fReverb )
{
	FASSERT_MSG( FAudio_bModuleInstalled,                                  "[ FAUDIO ] Error: System not installed !!!" );
	FASSERT_MSG( ((_VirtualEmitter_t *)m_pUser)->uProperties & _EMITTER_PROPERTIES_3D, "[ FAUDIO ] Error: Illegal call !!!" );
	FASSERT_MSG( FMATH_IS_UNIT_FLOAT( fReverb ),                     "[ FAUDIO ] Error: Invalid fReverb !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	////
	//
	f32 fTemp = ( poVirtualEmitter->fReverb - fReverb );
	fTemp = ( fTemp * fTemp );

	if( _SIGNIFICANT_FACTOR_CHANGE_SQ < fTemp )
	{
		poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_REVERB;
		poVirtualEmitter->fReverb        = fReverb;
	}
	//
	////

} // CFAudioEmitter::SetReverb

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::SetDuckable( BOOL bDuckable )
{
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	if( _EMITTER_PROPERTIES_DUCKABLE ^ ( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_DUCKABLE ) )
	{
		poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_DUCKABLE;
		if( bDuckable ) {
			poVirtualEmitter->uProperties |= _EMITTER_PROPERTIES_DUCKABLE;
		} else {
			poVirtualEmitter->uProperties &= ~_EMITTER_PROPERTIES_DUCKABLE;
		}
		SetVolume( poVirtualEmitter->fVolume );
	}

} // CFAudioEmitter::SetDuckable

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BOOL CFAudioEmitter::GetDuckable( void )
{
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	return ( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_DUCKABLE );

} // CFAudioEmitter::GetDuckable

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::DuckAll( f32 fVolumeFactor )
{
	if( ! FAudio_bModuleInstalled )
	{
		return;
	}

	FASSERT_MSG( FMATH_IS_UNIT_FLOAT( fVolumeFactor ), "[ FAUDIO ] Error: Invalid fVolumeFactor !!!" );

	////
	//
	f32 fTemp = ( fVolumeFactor - _fDuckingFactor );
	fTemp = ( fTemp * fTemp );

	if( _SIGNIFICANT_VOLUME_CHANGE_SQ > fTemp )
	{
		// Indistinguishable difference.
		return;
	}
	//
	////

	_fDuckingFactor = fVolumeFactor;

	_VirtualEmitter_t *poVirtualEmitter, *poVirtualEmitterNext;
	FLinkRoot_t *poVirtualEmittersList;

	for( u32 uIndex = 0; uIndex < _uMaxPriorityLevels; ++uIndex )
	{
		// 2D.
		poVirtualEmittersList = &( _paoVirtualEmittersListActive2D[ uIndex ] );
		poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

		while( poVirtualEmitter )
		{
			poVirtualEmitterNext             = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
			poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_DUCKING;
			poVirtualEmitter->poAudioEmitter->SetVolume( poVirtualEmitter->fVolume );
			poVirtualEmitter                 = poVirtualEmitterNext;
		}

		// 3D.
		poVirtualEmittersList = &( _paoVirtualEmittersListActive3D[ uIndex ] );
		poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

		while( poVirtualEmitter )
		{
			poVirtualEmitterNext             = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
			poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_DUCKING;
			poVirtualEmitter->poAudioEmitter->SetVolume( poVirtualEmitter->fVolume );
			poVirtualEmitter                 = poVirtualEmitterNext;
		}
	}

} // CFAudioEmitter::DuckAll

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::SetPriority( u8 uPriority )
{
	FASSERT_MSG( FAudio_bModuleInstalled,                   "[ FAUDIO ] Error: System not installed !!!" );
	FASSERT_MSG( ( _uMaxPriorityLevels > uPriority ), "[ FAUDIO ] Error: Invalid uPriority !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	if( uPriority == poVirtualEmitter->uPriority )
	{
		return;
	}

	flinklist_Remove( poVirtualEmitter->paoVirtualEmittersListActive, poVirtualEmitter );
	--( _paoRealEmittersLimits[ poVirtualEmitter->uPriority ].uPlaying );
	poVirtualEmitter->uPriority = uPriority;
	++( _paoRealEmittersLimits[ uPriority ].uPlaying );

	if( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_3D )
	{
		poVirtualEmitter->paoVirtualEmittersListActive = &( _paoVirtualEmittersListActive3D[ uPriority ] );
	}
	else
	{
		poVirtualEmitter->paoVirtualEmittersListActive = &( _paoVirtualEmittersListActive3D[ uPriority ] );
	}

	//// Keep list in volume order.
	//
	if( poVirtualEmitter->paoVirtualEmittersListActive->nCount )
	{
		// Scan right.
		_VirtualEmitter_t *poVirtualEmitterIterator;
		f32 fVolume = poVirtualEmitter->fVolumeDucked;
		FLinkRoot_t *poList = poVirtualEmitter->paoVirtualEmittersListActive;

		poVirtualEmitterIterator = (_VirtualEmitter_t *)flinklist_GetHead( poList );

		do
		{
			if( poVirtualEmitterIterator->fVolumeDucked <= fVolume )
			{
				flinklist_AddBefore( poList, poVirtualEmitterIterator, poVirtualEmitter );
				return;
			}

			poVirtualEmitterIterator = (_VirtualEmitter_t *)flinklist_GetNext( poList, poVirtualEmitterIterator );

		} while( poVirtualEmitterIterator );

		flinklist_AddTail( poList, poVirtualEmitter );
	}
	else
	{
		flinklist_AddTail( poVirtualEmitter->paoVirtualEmittersListActive, poVirtualEmitter );
	}
	//
	////

} // CFAudioEmitter::SetPriority

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

u32 CFAudioEmitter::GetPriority( void )
{
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	return poVirtualEmitter->uPriority;

} // CFAudioEmitter::GetPriority

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

//void CFAudioEmitter::Play( u32 uLoops /* = 1 */, f32 fFirstLoopStartOffsetInSeconds /* = 0.0f */ )
void CFAudioEmitter::Play( u32 uLoops /* = 1 */ )
{
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	if( FAUDIO_EMITTER_STATE_PLAYING == poVirtualEmitter->oeState )
	{
		return;
	}

	////
	//
	FDataWvbFile_Wave_t *poWave = (FDataWvbFile_Wave_t *)poVirtualEmitter->oWaveHandle;

//	FASSERT_MSG( ( fFirstLoopStartOffsetInSeconds < poWave->fLengthInSeconds ), "[ FAUDIO ] Error: Invalid fFirstLoopStartOffsetInSeconds !!!" );
	//
	////

	poVirtualEmitter->oeState        = FAUDIO_EMITTER_STATE_PLAYING;
	poVirtualEmitter->uStateChanges &= ( ~ ( _EMITTER_STATE_CHANGE_STOP | _EMITTER_STATE_CHANGE_PAUSE | _EMITTER_STATE_CHANGE_UNPAUSE ) );
	poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_PLAY;
//	poVirtualEmitter->uStateChanges |= ( _EMITTER_STATE_CHANGE_VOLUME | _EMITTER_STATE_CHANGE_PLAY );

//	poVirtualEmitter->fSecondsPlayed = fFirstLoopStartOffsetInSeconds;
	poVirtualEmitter->fSecondsPlayed = 0.0f;

	if( uLoops )
	{
		if( 1 < uLoops ) {
			poVirtualEmitter->uProperties |= _EMITTER_PROPERTIES_LOOPING;
		} else {
			poVirtualEmitter->uProperties &= ~_EMITTER_PROPERTIES_LOOPING;
		}	
		poVirtualEmitter->fSecondsToPlay = ( poWave->fLengthInSeconds * (f32)uLoops );
	}
	else
	{
		poVirtualEmitter->uProperties 	|= _EMITTER_PROPERTIES_LOOPING;
		poVirtualEmitter->fSecondsToPlay = FAUDIO_UNLIMITED_SECONDS;
	}

	_bSkipEmittersListenersWorkDelay = FALSE;

} // CFAudioEmitter::Play

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::Pause( BOOL bEnabled )
{
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	if( FAUDIO_EMITTER_STATE_STOPPED == poVirtualEmitter->oeState )
	{
		return;
	}

	if( bEnabled )
	{
		if( FAUDIO_EMITTER_STATE_PLAYING == poVirtualEmitter->oeState )
		{
			poVirtualEmitter->oeState        = FAUDIO_EMITTER_STATE_PAUSED;
			poVirtualEmitter->uStateChanges &= ( ~ ( _EMITTER_STATE_CHANGE_PLAY | _EMITTER_STATE_CHANGE_STOP | _EMITTER_STATE_CHANGE_UNPAUSE ) );
			poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_PAUSE;
		}
	}
	else
	{
		if( FAUDIO_EMITTER_STATE_PAUSED == poVirtualEmitter->oeState )
		{
			poVirtualEmitter->oeState        = FAUDIO_EMITTER_STATE_PLAYING;
			poVirtualEmitter->uStateChanges &= ( ~ ( _EMITTER_STATE_CHANGE_PLAY | _EMITTER_STATE_CHANGE_STOP | _EMITTER_STATE_CHANGE_PAUSE ) );
			poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_UNPAUSE;
		}
	}

} // CFAudioEmitter::Pause

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::StopAll( void )
{
	if( ! FAudio_bModuleInstalled )
	{
		return;
	}

	_VirtualEmitter_t *poVirtualEmitter;
	FLinkRoot_t *poVirtualEmittersList;

	for( u32 uIndex = 0; uIndex < _uMaxPriorityLevels; ++uIndex )
	{
		// 2D.
		poVirtualEmittersList = &( _paoVirtualEmittersListActive2D[ uIndex ] );
		poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

		while( poVirtualEmitter )
		{
			poVirtualEmitter->poAudioEmitter->Stop( FALSE );
			poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
		}

		// 3D.
		poVirtualEmittersList = &( _paoVirtualEmittersListActive3D[ uIndex ] );
		poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

		while( poVirtualEmitter )
		{
			poVirtualEmitter->poAudioEmitter->Stop( FALSE );
			poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
		}
	}

} // CFAudioEmitter::StopAll

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void CFAudioEmitter::Stop( BOOL bAfterCurrentLoop )
{
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	if( FAUDIO_EMITTER_STATE_STOPPED == poVirtualEmitter->oeState )
	{
		return;
	}

	poVirtualEmitter->uProperties &= ~_EMITTER_PROPERTIES_LOOPING;

	if( ! bAfterCurrentLoop )
	{
		poVirtualEmitter->oeState        = FAUDIO_EMITTER_STATE_STOPPED;
		poVirtualEmitter->uStateChanges &= ( ~ ( _EMITTER_STATE_CHANGE_PLAY | _EMITTER_STATE_CHANGE_PAUSE | _EMITTER_STATE_CHANGE_UNPAUSE ) );
		poVirtualEmitter->uStateChanges |= _EMITTER_STATE_CHANGE_STOP;
	}
	else
	{
		FDataWvbFile_Wave_t *poWave      = (FDataWvbFile_Wave_t *)poVirtualEmitter->oWaveHandle;
		poVirtualEmitter->fSecondsToPlay = ( ( poWave->fLengthInSeconds * (f32)( (u32)( poVirtualEmitter->fSecondsPlayed / poWave->fLengthInSeconds ) ) ) + poWave->fLengthInSeconds );
	}

	_bSkipEmittersListenersWorkDelay = FALSE;

} // CFAudioEmitter::Stop

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FAudio_EmitterState_e CFAudioEmitter::GetState( void )
{
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	return (FAudio_EmitterState_e) poVirtualEmitter->oeState;

} // CFAudioEmitter::GetState

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

f32 CFAudioEmitter::GetSecondsPlayed( void )
{
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	return poVirtualEmitter->fSecondsPlayed;

} // CFAudioEmitter::GetSecondsPlayed

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

f32 CFAudioEmitter::GetSecondsToPlay( void )
{
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	////
	//
	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	FASSERT_MSG( ( FWORLD_USERTYPE_AUDIO_EMITTER_INACTIVE != poVirtualEmitter->poAudioEmitter->m_nUser ), "[ FAUDIO ] Error: Invalid emitter !!!" );
	//
	////

	return poVirtualEmitter->fSecondsToPlay;

} // CFAudioEmitter::GetSecondsToPlay

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FAudio_Error_e CFAudioEmitter::Play2D(	FAudio_WaveHandle_t oWaveHandle,
										f32 fVolume /* = 1.0f */,
										u8 uPriority /* = FAudio_EmitterDefaultPriorityLevel */,
										BOOL bDuckable /* = TRUE */,
										u32 uLoops /* = 1 */,
//										f32 fFirstLoopStartOffsetInSeconds /* = 0.0f */,
										f32 fPanLeftRight /* = 0.0f */,
										f32 fFrequencyFactor /* = 1.0f */,
										CFAudioEmitter **ppUserAudioEmitter )
{
	if( ! FAudio_bModuleInstalled )
	{
		return FAUDIO_ERROR;
	}

	CFAudioEmitter *poAudioEmitter = Create2D( oWaveHandle, uPriority, ppUserAudioEmitter );
	if( poAudioEmitter )
	{
		poAudioEmitter->SetVolume( fVolume );
		poAudioEmitter->SetDuckable( bDuckable );
		poAudioEmitter->SetPan( fPanLeftRight );
		poAudioEmitter->SetFrequencyFactor( fFrequencyFactor );
		poAudioEmitter->SetEndOfPlayCallback( _AutoDestroyEmitterEndOfPlayCallback );
#if !FANG_PRODUCTION_BUILD
		poAudioEmitter->m_pszModuleOwner = NULL;
		poAudioEmitter->m_nOwnerModuleLine = 0;
#endif
//		poAudioEmitter->Play( uLoops, fFirstLoopStartOffsetInSeconds );
		poAudioEmitter->Play( uLoops );
		_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)poAudioEmitter->m_pUser;
		poVirtualEmitter->uProperties |= _EMITTER_PROPERTIES_FIRENFORGET;
		return FAUDIO_NO_ERROR;
	}
	else
	{
		return FAUDIO_ERROR;
	}

} // CFAudioEmitter::Play2D

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FAudio_Error_e CFAudioEmitter::Play3D(	FAudio_WaveHandle_t oWaveHandle,
										const CFVec3A *poVecPosition_WS,
										f32 fRadiusOuter,
//										f32 fRadiusInner = DS3D_DEFAULTMINDISTANCE,
										f32 fVolume /* = 1.0f */,
										u8 uPriority /* = FAudio_EmitterDefaultPriorityLevel */,
										BOOL bDuckable /* = TRUE */,
										u32 uLoops /* = 1 */,
										f32 fFrequencyFactor /* = 1.0f */,
//										f32 fFirstLoopStartOffsetInSeconds /* = 0.0f */ )
										f32 fSpawnRadiusFactor /* = -1.0f */,
										BOOL bAutoUpdatePosition /* = FALSE */,
										CFAudioEmitter **ppUserAudioEmitter )
{
	if( ! FAudio_bModuleInstalled )
	{
		return FAUDIO_ERROR;
	}

	if( ! FWorld_pWorld )
	{
		return FAUDIO_ERROR;
	}

	_VirtualListener_t *poVirtualListener;
	u32 uIndex;

	////
	//
	/*if( 0.0f < fSpawnRadiusFactor )
	{
		for( uIndex = 0; uIndex < _uActiveVirtualListeners; ++uIndex )
		{
			poVirtualListener = &( _aoVirtualListeners[ uIndex ] );

			_oTempVec3A = poVirtualListener->poXfmCurrentOrientation_WS->m_MtxF.m_vPos;
			_oTempVec3A.Sub( *( poVecPosition_WS ) );

			if( _oTempVec3A.MagSq() <= ( fSpawnRadiusFactor * fSpawnRadiusFactor * fRadiusOuter * fRadiusOuter ) )
			{
				break;
			}
		}
		//
		////

		if( ! ( uIndex < _uActiveVirtualListeners ) )
		{
			return FAUDIO_ERROR;
		}
	}*/
	// !!Nate
	if( fSpawnRadiusFactor > 0.0f && uLoops == 1)
	{
		for( uIndex = 0; uIndex < _uActiveVirtualListeners; ++uIndex )
		{
			poVirtualListener = &( _aoVirtualListeners[ uIndex ] );

			_oTempVec3A = poVirtualListener->poXfmCurrentOrientation_WS->m_MtxF.m_vPos;
			_oTempVec3A.Sub( *( poVecPosition_WS ) );

			if( _oTempVec3A.MagSq() < ( fSpawnRadiusFactor * fSpawnRadiusFactor * fRadiusOuter * fRadiusOuter ) )
			{
				break;
			}
		}
		//
		////

		if( uIndex == _uActiveVirtualListeners ) 
		{
			return FAUDIO_ERROR;
		}
	}

	CFAudioEmitter *poAudioEmitter = Create3D( oWaveHandle, uPriority, poVecPosition_WS, fRadiusOuter, bAutoUpdatePosition, ppUserAudioEmitter );
	if( poAudioEmitter )
	{
//		poAudioEmitter->SetRadius( fRadiusOuter, fRadiusInner );
//		poAudioEmitter->SetRadius( fRadiusOuter, DS3D_DEFAULTMINDISTANCE );
		poAudioEmitter->SetVolume( fVolume );
		poAudioEmitter->SetDuckable( bDuckable );
		poAudioEmitter->SetFrequencyFactor( fFrequencyFactor );
		poAudioEmitter->SetEndOfPlayCallback( _AutoDestroyEmitterEndOfPlayCallback );
#if !FANG_PRODUCTION_BUILD
		poAudioEmitter->m_pszModuleOwner = NULL;
		poAudioEmitter->m_nOwnerModuleLine = 0;
#endif
//		poAudioEmitter->Play( uLoops, fFirstLoopStartOffsetInSeconds );
		poAudioEmitter->Play( uLoops );
		_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)poAudioEmitter->m_pUser;
		poVirtualEmitter->uProperties |= _EMITTER_PROPERTIES_FIRENFORGET;
		return FAUDIO_NO_ERROR;
	}
	else
	{
		return FAUDIO_ERROR;
	}

} // CFAudioEmitter::Play3D

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BOOL CFAudioEmitter::Is3D( void ) {
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	return !!( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_3D );
} // Is3D;


BOOL CFAudioEmitter::IsFireNForget( void ) {	 
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	return !!( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_FIRENFORGET );
}

void CFAudioEmitter::SetPauseLevel( FAudio_PauseLevel_e eNewPauseLevel ) {
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	poVirtualEmitter->uPauseLevel = eNewPauseLevel;
}

FAudio_PauseLevel_e CFAudioEmitter::GetPauseLevel( void ) {
	FASSERT_MSG( FAudio_bModuleInstalled, "[ FAUDIO ] Error: System not installed !!!" );

	_VirtualEmitter_t *poVirtualEmitter = (_VirtualEmitter_t *)m_pUser;

	return (FAudio_PauseLevel_e) poVirtualEmitter->uPauseLevel;
}

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void _AutoDestroyEmitterEndOfPlayCallback( CFAudioEmitter *poAudioEmitter )
{
	poAudioEmitter->Destroy();

} // _AutoDestroyEmitterEndOfPlayCallback

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

#if !FANG_PRODUCTION_BUILD

// PC port: when the emitters run out (game.cpp asks for 80), every new sound
// is dropped, and all the log said was "Create3D() failed" five times. Say what
// is holding them instead: a sound the game forgot to destroy shows up here as
// the same wave over and over, a busy fight as a spread of different ones.
static void _ReportEmitterPoolExhausted( cchar *pszWho )
{
	static u32 _uReportsLeft = 3;

	FLinkRoot_t *poList;
	_VirtualEmitter_t *poVirtualEmitter;
	FDataWvbFile_Wave_t *poWave;
	u32 uPass, uList, uIndex;
	u32 uPlaying = 0, uPaused = 0, uStopped = 0, uLooping = 0, uFireAndForget = 0, uHeldByGame = 0;

	struct {
		cchar *pszName;
		u32 uCount;
	} aWaves[ 12 ];
	u32 uNumWaves = 0;

	if( !_uReportsLeft ) {
		return;
	}
	--_uReportsLeft;

	for( uPass = 0; uPass < 2; ++uPass ) {
		for( uList = 0; uList < _uMaxPriorityLevels; ++uList ) {
			poList = uPass ? &( _paoVirtualEmittersListActive3D[ uList ] ) : &( _paoVirtualEmittersListActive2D[ uList ] );

			for( poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetHead( poList );
				 poVirtualEmitter;
				 poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poList, poVirtualEmitter ) ) {

				switch( poVirtualEmitter->oeState ) {
				case FAUDIO_EMITTER_STATE_PLAYING:	++uPlaying;	break;
				case FAUDIO_EMITTER_STATE_PAUSED:	++uPaused;	break;
				default:							++uStopped;	break;
				}

				if( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_LOOPING ) {
					++uLooping;
				}
				if( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_FIRENFORGET ) {
					++uFireAndForget;
				}
				if( poVirtualEmitter->ppUserAudioEmitter ) {
					// the game kept a pointer to this one, so only the game can end it
					++uHeldByGame;
				}

				poWave = (FDataWvbFile_Wave_t *)poVirtualEmitter->oWaveHandle;
				if( poWave ) {
					for( uIndex = 0; uIndex < uNumWaves; ++uIndex ) {
						if( !fclib_stricmp( aWaves[ uIndex ].pszName, poWave->szName ) ) {
							++aWaves[ uIndex ].uCount;
							break;
						}
					}
					if( ( uIndex == uNumWaves ) && ( uNumWaves < ( sizeof( aWaves ) / sizeof( aWaves[0] ) ) ) ) {
						aWaves[ uNumWaves ].pszName = poWave->szName;
						aWaves[ uNumWaves ].uCount  = 1;
						++uNumWaves;
					}
				}
			}
		}
	}

	DEVPRINTF( "[ FAUDIO ] %s: all %u emitters are in use - playing %u, paused %u, stopped %u; %u looping, %u fire and forget, %u held by the game.\n",
			   pszWho, _uMaxVirtualEmitters, uPlaying, uPaused, uStopped, uLooping, uFireAndForget, uHeldByGame );

	for( uIndex = 0; uIndex < uNumWaves; ++uIndex ) {
		DEVPRINTF( "[ FAUDIO ]     %2u x '%s'\n", aWaves[ uIndex ].uCount, aWaves[ uIndex ].pszName );
	}
}

#endif

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void _TrackEmittersProgress( FLinkRoot_t *poVirtualEmittersListActive )
{
	FLinkRoot_t *poVirtualEmittersList;
	_VirtualEmitter_t *poVirtualEmitter;
	u32 uList;

	for( uList = 0; uList < _uMaxPriorityLevels; ++uList )
	{
		poVirtualEmittersList = &( poVirtualEmittersListActive[ uList ] );
		poVirtualEmitter      = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );

		while( poVirtualEmitter )
		{
			if( ( FAUDIO_EMITTER_STATE_PLAYING == poVirtualEmitter->oeState ) &&
				!( poVirtualEmitter->uStateChanges & _EMITTER_STATE_CHANGE_PLAY ) )
			{
				poVirtualEmitter->fSecondsPlayed += ( FLoop_fRealPreviousLoopSecs * poVirtualEmitter->fFrequencyFactor );

				if( ( 0.0f <= poVirtualEmitter->fSecondsToPlay ) &&		// Infinitely looping emitters don't stop by themselves.
					( poVirtualEmitter->fSecondsToPlay <= poVirtualEmitter->fSecondsPlayed ) )
				{
					poVirtualEmitter->oeState        = FAUDIO_EMITTER_STATE_STOPPED;
					poVirtualEmitter->uStateChanges  = _EMITTER_STATE_CHANGE_STOP;
					_bSkipEmittersListenersWorkDelay = FALSE;
				}
			}

			poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
		}
	}

} // _TrackEmittersProgress

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void _ApplyRealEmittersChanges( FLinkRoot_t *poVirtualEmittersListActive ) {
	FLinkRoot_t *poVirtualEmittersList;
	_VirtualEmitter_t *poVirtualEmitter;
	_RealEmitter_t *poReal;
	CFVec3A vPos_LS;
	u32 uList;
	f32 fVolume;

	for( uList = 0; uList < _uMaxPriorityLevels; ++uList ) {
		poVirtualEmittersList = &poVirtualEmittersListActive[ uList ];

		poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );
		while( poVirtualEmitter ) {

			if( poVirtualEmitter->poRealEmitter ) {
				poReal = poVirtualEmitter->poRealEmitter;	// PC port: DirectSound or OpenAL, see _Voice*

				// Position, Velocity, Radius, Doppler.
				if( poVirtualEmitter->poVirtualListenerCurrent ) {

					if( ( ( _EMITTER_STATE_CHANGE_POSITION | _EMITTER_STATE_CHANGE_DOPPLER ) & poVirtualEmitter->uStateChanges ) ||
						( _LISTENER_STATE_CHANGE_ORIENTATION & poVirtualEmitter->poVirtualListenerCurrent->uStateChange ) ) {
						
						// Position.
						poVirtualEmitter->poVirtualListenerCurrent->poXfmCurrentOrientation_WS->TransformPointR( vPos_LS.v3, poVirtualEmitter->poVecCurrentPosition_WS->v3 );

						// Velocity.
						// Emitter velocity.
						_oTempVec3A = *( poVirtualEmitter->poVecCurrentPosition_WS );
						_oTempVec3A.Sub( *( poVirtualEmitter->poVecPreviousPosition_WS ) );

						// Emitter and listener combined velocity.
						_oTempVec3A.Sub( *( poVirtualEmitter->poVirtualListenerCurrent->poVecVelocity_WS ) );
						_oTempVec3A.Mul( _fOOEmittersListenersWorkDelay );

						poVirtualEmitter->poVirtualListenerCurrent->poXfmCurrentOrientation_WS->TransformDirR( _oTempVec3A_Velocity.v3, _oTempVec3A.v3 );

						// PC port: the Xbox gave each buffer the emitter's Doppler factor
						// (0 unless SetDopplerFactor() - only projectiles, at 2), where
						// DirectSound and OpenAL have one for the listener. Scaling the
						// velocity is the same thing: both multiply it by the factor.
						_oTempVec3A_Velocity.Mul( poVirtualEmitter->fDopplerFactor );

						// Radius, Doppler.
						_VoiceSet3D( poReal, vPos_LS, _oTempVec3A_Velocity, poVirtualEmitter->fRadiusOuter );
					} else {
						_VoiceStill( poReal );
					}
				}

				// PC port: distance attenuation, see _RolloffCurveGain().
				BOOL bRolloffChanged = FALSE;
				if( ( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_3D ) && poVirtualEmitter->poVirtualListenerCurrent ) {
					poVirtualEmitter->poVirtualListenerCurrent->poXfmCurrentOrientation_WS->TransformPointR( _oTempVec3A.v3, poVirtualEmitter->poVecCurrentPosition_WS->v3 );
					f32 fGain = _RolloffCurveGain( _oTempVec3A.Mag(), poVirtualEmitter->fRadiusOuter );
					if( FMATH_FABS( fGain - poVirtualEmitter->fRolloffGain ) > 0.005f ) {
						poVirtualEmitter->fRolloffGain = fGain;
						bRolloffChanged = TRUE;
					}
				}

				// Volume.
				if( FAudio_bMasterSfxVolChanged || bRolloffChanged ||
					poVirtualEmitter->uStateChanges & _EMITTER_STATE_CHANGE_VOLUME ) {
					fVolume = FAudio_fMasterSfxUnitVol * poVirtualEmitter->fVolumeDucked;
					s32 nVolume = _anVolumes[ fmath_FloatToU32( _UNIQUE_FLOAT_VOL_LEVEL_INDICES * fVolume ) ];
					if( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_3D ) {
						// The Xbox scaled amplitude by the curve: 20 dB per decade.
						f32 fGain = poVirtualEmitter->fRolloffGain;
						nVolume = ( fGain <= 0.00001f ) ? DSBVOLUME_MIN : nVolume + (s32)( 2000.0f * log10( fGain ) );
						FMATH_CLAMP( nVolume, DSBVOLUME_MIN, DSBVOLUME_MAX );
					}
					_VoiceSetVolume( poReal, nVolume );
				}
				
				// Frequency.
				if( _EMITTER_STATE_CHANGE_FREQUENCY & poVirtualEmitter->uStateChanges ) {
					_VoiceSetFrequency( poReal, poVirtualEmitter );
				}

				// Pan.
				if( _EMITTER_STATE_CHANGE_PAN & poVirtualEmitter->uStateChanges ) {
					_VoiceSetPan( poReal, poVirtualEmitter );
				}

				// Play / unpause.
				if( ( _EMITTER_STATE_CHANGE_PLAY | _EMITTER_STATE_CHANGE_UNPAUSE ) & poVirtualEmitter->uStateChanges ) {
					_VoicePlay( poReal, poVirtualEmitter, !( _EMITTER_STATE_CHANGE_PLAY & poVirtualEmitter->uStateChanges ) );
				}
			}

			poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
		}
	}
} // _ApplyRealEmittersChanges

void _InvokeEmittersEndofplayCallbacks( FLinkRoot_t *poVirtualEmittersListActive )
{
	FLinkRoot_t *poVirtualEmittersList;
	_VirtualEmitter_t *poVirtualEmitter, *poVirtualEmitterNext;
	u32 uList;

	for( uList = 0; uList < _uMaxPriorityLevels; ++uList )
	{
		poVirtualEmittersList = &( poVirtualEmittersListActive[ uList ] );

		poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );
		while( poVirtualEmitter )
		{
			if( ( _EMITTER_STATE_CHANGE_STOP & poVirtualEmitter->uStateChanges ) &&
				( !( poVirtualEmitter->uProperties & _EMITTER_PROPERTIES_LOOPING ) ) )
			{
				poVirtualEmitterNext = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );

				poVirtualEmitter->uStateChanges = _EMITTER_STATE_CHANGE_NONE;

				if( poVirtualEmitter->pEndOfPlayCallback )
				{
					poVirtualEmitter->pEndOfPlayCallback( poVirtualEmitter->poAudioEmitter );
				}

				poVirtualEmitter = poVirtualEmitterNext;
				continue;
			}

			poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );
		}
	}

} // _InvokeEmittersEndofplayCallbacks

static void _DestroyAllEmittersFromABank( FAudio_BankHandle_t hBank ) {
	_VirtualEmitter_t *poVirtualEmitter, *pNextVEmitter;
	FLinkRoot_t *poVirtualEmittersList;
	FDataWvbFile_Wave_t *pWave;

	for( u32 uIndex = 0; uIndex < _uMaxPriorityLevels; ++uIndex ) {
		// 2D.
		poVirtualEmittersList = &_paoVirtualEmittersListActive2D[ uIndex ];

		poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );
		while( poVirtualEmitter ) {
			// grab the next virtual emitter
			pNextVEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );

			pWave = (FDataWvbFile_Wave_t *)poVirtualEmitter->oWaveHandle;
			if( pWave->oBankHandle == hBank ) {
				poVirtualEmitter->poAudioEmitter->Destroy();
			}
			// move to the next emitter
			poVirtualEmitter = pNextVEmitter;
		}

		// 3D.
		poVirtualEmittersList = &_paoVirtualEmittersListActive3D[ uIndex ];

		poVirtualEmitter = (_VirtualEmitter_t *)flinklist_GetHead( poVirtualEmittersList );
		while( poVirtualEmitter ) {
			// grab the next virtual emitter
			pNextVEmitter = (_VirtualEmitter_t *)flinklist_GetNext( poVirtualEmittersList, poVirtualEmitter );

			pWave = (FDataWvbFile_Wave_t *)poVirtualEmitter->oWaveHandle;
			if( pWave->oBankHandle == hBank ) {
				poVirtualEmitter->poAudioEmitter->Destroy();
			}
			// move to the next emitter
			poVirtualEmitter = pNextVEmitter;
		}
	}
}


//////////////////////////////////////////////////////////////////////////////////
// CFAudioStream Methods
//
// PC port: this platform originally had no streaming support at all, so music,
// ambience and every spoken line (the .wvs files) were silent. Streams are
// played here through a looping DirectSound ring buffer. A worker thread keeps
// about a second of decoded PCM ahead of the play cursor, reading the .wvs
// file (a FDX8Data_WvsFile_Header_t followed by Xbox ADPCM blocks) and
// decoding it with _DecodeWave. State and callbacks follow the Xbox
// implementation in fxbaudio.cpp: Create() leaves the stream STOPPED, looping
// is by whole-file repeats, and a finite stream stops once fSecondsToPlay
// seconds of content have played, firing the end-of-play callback from
// faudio_Work() on the main thread.
//
// Progress is measured from the DirectSound play cursor rather than from
// frame time, so it stays correct at any framerate and across load hitches.
//
// With OpenAL the ring is plain memory instead: the worker moves it to the
// stream's source in short buffers of 16-bit stereo (mono is copied to both
// sides) with the pan applied the way DirectSound pans, and plays them on
// direct channels, so music and speech sound as they do through DirectSound
// in every output mode. The short queue keeps SetPan() (the barter bot's
// attract loop pans every frame) close to immediate. Progress comes from the
// buffers played plus the source's offset into the current one.
//////////////////////////////////////////////////////////////////////////////////

#define _STREAM_BUFFER_SECS			( 2 )		// ring buffer length
#define _STREAM_FILL_AHEAD_SECS		( 1.0f )	// decoded audio kept ahead of the play cursor
#define _STREAM_THREAD_PERIOD_MS	( 20 )
#define _STREAM_AL_BUFFERS			( 8 )		// OpenAL: buffers per stream source
#define _STREAM_AL_BUFFER_FRAMES	( 1024 )	// OpenAL: frames per buffer (about 1/40 s)

struct _PcStream_t {
	CFAudioStream *poAudioStream;

	BOOL bIsActive;
	HANDLE hFile;
	char szName[ FAUDIO_MAX_ASSET_NAME_LENGTH + 1 ];

	FDX8Data_WvsFile_Header_t oHeader;
	u32 uChannels;
	u32 uBlockBytes;			// compressed bytes per block (0 for PCM)
	u32 uFrameBytes;			// 2 * channels
	u32 uDataPos;				// bytes of audio data consumed from the file

	LPDIRECTSOUNDBUFFER poDSBuffer;
	u32 uBufferBytes;
	u32 uWriteOffset;			// ring buffer position of the next byte to write

	// OpenAL: the ring is pauRing, read from uRingRead. The buffers are made
	// with the source and kept for the life of the audio system.
	u8 *pauRing;
	u32 uRingRead;
	ALuint uALSource;
	ALuint auALBuffers[ _STREAM_AL_BUFFERS ];
	ALuint auALFree[ _STREAM_AL_BUFFERS ];
	u32 uALFree;
	u32 auALQueuedFrames[ _STREAM_AL_BUFFERS ];	// frames in each queued buffer, oldest at uALQueueHead
	u32 uALQueueHead;
	u32 uALQueued;
	u64 uALFramesDone;			// frames in the buffers played and taken back since Play()
	u32 uLastPlayOffset;		// play cursor at the previous progress update
	BOOL bEndOfData;			// non-looping stream has written all its data (silence follows)
	u64 uPlayedBytes;			// PCM bytes played since Play()

	f32 fVolume;
	f32 fPanLeftRight;
	f32 fFrequencyFactor;
	f32 fLengthInSeconds;
	f32 fSecondsPlayed;
	f32 fSecondsToPlay;

	BOOL bIsLooping;
	BOOL bIgnoreInPauseMode;
	BOOL bTreatAsSfx;
	BOOL bReachedEnd;			// set by the feeder, consumed by faudio_Work()
	BOOL bStopCallbackPending;

	FAudio_StreamState_e oeState;
	FAudio_PauseLevel_e ePauseLevel;
	CFAudioStream::FAudio_StreamEndOfPlayCallback_t *pEndOfPlayCallback;
};

static _PcStream_t *_paoPcStreams;
static CFAudioStream *_paoPcAudioStreams;
static u32 _uMaxPcStreams;
static CRITICAL_SECTION _oStreamLock;
static HANDLE _hStreamThread, _hStreamThreadStop;
static FAudio_PauseLevel_e _ePauseLevelStreams;
static u8 *_pauStreamReadBuff;			// shared by the feeder thread only
static s16 *_panStreamPcmBuff;
static u32 _uStreamReadBuffBytes;
static s16 *_panStreamALBuff;			// OpenAL: one buffer of stereo on its way to the source

static void _StreamApplyVolume( _PcStream_t *poStream ) {
	if( _bOpenAL ? ! poStream->uALSource : ! poStream->poDSBuffer ) {
		return;
	}
	f32 fVolume = ( poStream->bTreatAsSfx ? FAudio_fMasterSfxUnitVol : FAudio_fMasterMusicUnitVol ) * poStream->fVolume;
	FMATH_CLAMP( fVolume, 0.0f, 1.0f );
	s32 nVolume = _anVolumes[ fmath_FloatToU32( _UNIQUE_FLOAT_VOL_LEVEL_INDICES * fVolume ) ];
	if( _bOpenAL ) {
		FDX8AL.alSourcef( poStream->uALSource, AL_GAIN, _ALGainFromVolume( nVolume ) );
		return;
	}
	poStream->poDSBuffer->SetVolume( nVolume );
}

// OpenAL: DirectSound's pan as left/right gains (see _VoiceSetPan).
static void _StreamPanGains( f32 fPan, f32 *pfLeft, f32 *pfRight ) {
	FMATH_CLAMP( fPan, -1.0f, 1.0f );
	f32 fFar = _ALGainFromVolume( _anVolumes[ fmath_FloatToU32( _UNIQUE_FLOAT_VOL_LEVEL_INDICES * ( 1.0f - FMATH_FABS( fPan ) ) ) ] );
	*pfLeft = ( fPan > 0.0f ) ? fFar : 1.0f;
	*pfRight = ( fPan < 0.0f ) ? fFar : 1.0f;
}

static void _StreamApplyPan( _PcStream_t *poStream ) {
	if( _bOpenAL ) {
		return;		// applied as the audio goes to the source, see _StreamALSubmit()
	}
	if( ! poStream->poDSBuffer ) {
		return;
	}
	// Same mapping the 2D emitters use.
	if( 0.0f <= poStream->fPanLeftRight ) {
		poStream->poDSBuffer->SetPan( - _anVolumes[ fmath_FloatToU32( _UNIQUE_FLOAT_VOL_LEVEL_INDICES * ( 1.0f - poStream->fPanLeftRight ) ) ] );
	} else {
		poStream->poDSBuffer->SetPan( + _anVolumes[ fmath_FloatToU32( _UNIQUE_FLOAT_VOL_LEVEL_INDICES * ( 1.0f + poStream->fPanLeftRight ) ) ] );
	}
}

static void _StreamApplyFrequency( _PcStream_t *poStream ) {
	if( _bOpenAL ? ! poStream->uALSource : ! poStream->poDSBuffer ) {
		return;
	}
	u32 uRate = poStream->oHeader.WavFormat.WaveFormatEx.nSamplesPerSec;
	u32 uNewFreq = fmath_FloatToU32( poStream->fFrequencyFactor * (f32)uRate );
	FMATH_CLAMP( uNewFreq, DSBFREQUENCY_MIN, DSBFREQUENCY_MAX );
	if( _bOpenAL ) {
		FDX8AL.alSourcef( poStream->uALSource, AL_PITCH, (f32)uNewFreq / (f32)uRate );
		return;
	}
	poStream->poDSBuffer->SetFrequency( uNewFreq );
}

// Stops the output where it is (Pause, Stop, the end of a finite stream).
static void _StreamOutStop( _PcStream_t *poStream ) {
	if( _bOpenAL ) {
		if( poStream->uALSource ) {
			FDX8AL.alSourcePause( poStream->uALSource );
		}
	} else if( poStream->poDSBuffer ) {
		poStream->poDSBuffer->Stop();
	}
}

// OpenAL: stops the source and takes all its buffers back. Caller holds _oStreamLock.
static void _StreamALReset( _PcStream_t *poStream ) {
	if( poStream->uALSource ) {
		FDX8AL.alSourceStop( poStream->uALSource );
		FDX8AL.alSourcei( poStream->uALSource, AL_BUFFER, 0 );
	}
	for( u32 i = 0; i < _STREAM_AL_BUFFERS; ++i ) {
		poStream->auALFree[ i ] = poStream->auALBuffers[ i ];
	}
	poStream->uALFree = _STREAM_AL_BUFFERS;
	poStream->uALQueueHead = 0;
	poStream->uALQueued = 0;
	poStream->uALFramesDone = 0;
	poStream->uRingRead = 0;
}

// OpenAL: takes back the buffers the source has finished. Caller holds _oStreamLock.
static void _StreamALUnqueue( _PcStream_t *poStream ) {
	ALint nProcessed = 0;
	FDX8AL.alGetSourcei( poStream->uALSource, AL_BUFFERS_PROCESSED, &nProcessed );
	while( ( nProcessed-- > 0 ) && poStream->uALQueued ) {
		ALuint uBuffer = 0;
		FDX8AL.alSourceUnqueueBuffers( poStream->uALSource, 1, &uBuffer );
		poStream->uALFramesDone += poStream->auALQueuedFrames[ poStream->uALQueueHead ];
		poStream->uALQueueHead = ( poStream->uALQueueHead + 1 ) % _STREAM_AL_BUFFERS;
		--poStream->uALQueued;
		poStream->auALFree[ poStream->uALFree++ ] = uBuffer;
	}
}

static u32 _StreamRingPending( const _PcStream_t *poStream ) {
	return ( poStream->uWriteOffset + poStream->uBufferBytes - poStream->uRingRead ) % poStream->uBufferBytes;
}

// OpenAL: moves decoded audio from the ring into free buffers, as 16-bit
// stereo panned like DirectSound, and queues them. Caller holds _oStreamLock.
static void _StreamALSubmit( _PcStream_t *poStream ) {
	f32 fLeft, fRight;
	_StreamPanGains( poStream->fPanLeftRight, &fLeft, &fRight );
	BOOL bStereo = ( poStream->uChannels == 2 );

	while( poStream->uALFree ) {
		u32 uFrames = _StreamRingPending( poStream ) / poStream->uFrameBytes;
		if( uFrames == 0 ) {
			break;
		}
		if( ( uFrames < _STREAM_AL_BUFFER_FRAMES ) && ! poStream->bEndOfData && ( poStream->uALQueued >= 2 ) ) {
			break;		// wait for a whole buffer's worth
		}
		uFrames = FMATH_MIN( uFrames, (u32)_STREAM_AL_BUFFER_FRAMES );

		// Frames never straddle the end of the ring (it and every write are whole frames).
		s16 *pnOut = _panStreamALBuff;
		for( u32 i = 0; i < uFrames; ++i ) {
			const s16 *pnIn = (const s16 *)( poStream->pauRing + poStream->uRingRead );
			f32 fL = (f32)pnIn[ 0 ];
			f32 fR = bStereo ? (f32)pnIn[ 1 ] : fL;
			pnOut[ 0 ] = (s16)( fL * fLeft );
			pnOut[ 1 ] = (s16)( fR * fRight );
			pnOut += 2;
			poStream->uRingRead += poStream->uFrameBytes;
			if( poStream->uRingRead >= poStream->uBufferBytes ) {
				poStream->uRingRead = 0;
			}
		}

		ALuint uBuffer = poStream->auALFree[ --poStream->uALFree ];
		FDX8AL.alBufferData( uBuffer, AL_FORMAT_STEREO16, _panStreamALBuff, uFrames * 4, poStream->oHeader.WavFormat.WaveFormatEx.nSamplesPerSec );
		FDX8AL.alSourceQueueBuffers( poStream->uALSource, 1, &uBuffer );
		poStream->auALQueuedFrames[ ( poStream->uALQueueHead + poStream->uALQueued ) % _STREAM_AL_BUFFERS ] = uFrames;
		++poStream->uALQueued;
	}
}

// OpenAL: the stream slot's source and buffers, made on first use.
static BOOL _StreamALMakeSource( _PcStream_t *poStream ) {
	if( poStream->uALSource ) {
		return TRUE;
	}

	FDX8AL.alGetError();
	FDX8AL.alGenSources( 1, &poStream->uALSource );
	if( FDX8AL.alGetError() != AL_NO_ERROR ) {
		poStream->uALSource = 0;
		return FALSE;
	}
	FDX8AL.alGenBuffers( _STREAM_AL_BUFFERS, poStream->auALBuffers );
	if( FDX8AL.alGetError() != AL_NO_ERROR ) {
		FDX8AL.alDeleteSources( 1, &poStream->uALSource );
		poStream->uALSource = 0;
		fang_MemZero( poStream->auALBuffers, sizeof( poStream->auALBuffers ) );
		return FALSE;
	}

	ALuint uSource = poStream->uALSource;
	FDX8AL.alSourcei( uSource, AL_SOURCE_RELATIVE, AL_TRUE );
	FDX8AL.alSource3f( uSource, AL_POSITION, 0.0f, 0.0f, 0.0f );
	FDX8AL.alSourcef( uSource, AL_ROLLOFF_FACTOR, 0.0f );
	if( fdx8openal_HasDirectChannels() ) {
		FDX8AL.alSourcei( uSource, AL_DIRECT_CHANNELS_SOFT, AL_TRUE );
	}
	if( fdx8openal_HasSpatialize() ) {
		FDX8AL.alSourcei( uSource, AL_SOURCE_SPATIALIZE_SOFT, AL_FALSE );
	}
	return TRUE;
}

static void _StreamSeekToStart( _PcStream_t *poStream ) {
	SetFilePointer( poStream->hFile, sizeof( FDX8Data_WvsFile_Header_t ), NULL, FILE_BEGIN );
	poStream->uDataPos = 0;
}

// Reads and decodes whole blocks into the ring buffer until it holds at least
// uTargetAhead bytes beyond the play cursor (uAhead is the current amount).
// Caller holds _oStreamLock.
static void _StreamFill( _PcStream_t *poStream, u32 uAhead, u32 uTargetAhead ) {
	const FDX8Data_WaveFormatEx_t *poFormat = &poStream->oHeader.WavFormat;
	u32 uBlockBytes = poStream->uBlockBytes ? poStream->uBlockBytes : ( 64 * poStream->uFrameBytes );
	u32 uMaxAhead = poStream->uBufferBytes - ( 64 * 2 * poStream->uFrameBytes );

	while( uAhead < uTargetAhead && uAhead < uMaxAhead ) {
		u32 uDecodedBytes = 0;

		if( ! poStream->bEndOfData ) {
			u32 uRemaining = poStream->oHeader.nNumBytes - poStream->uDataPos;

			if( uRemaining == 0 ) {
				if( poStream->bIsLooping && poStream->oHeader.nNumBytes ) {
					_StreamSeekToStart( poStream );
					continue;
				}
				poStream->bEndOfData = TRUE;
				continue;
			}

			u32 uWant = FMATH_MIN( uBlockBytes, uRemaining );
			DWORD dwRead = 0;
			if( ! ReadFile( poStream->hFile, _pauStreamReadBuff, uWant, &dwRead, NULL ) || dwRead == 0 ) {
				// Truncated file: treat like the end of the data.
				poStream->oHeader.nNumBytes = poStream->uDataPos;
				continue;
			}
			poStream->uDataPos += dwRead;

			uDecodedBytes = _DecodedByteCount( poFormat, dwRead );
			_DecodeWave( poFormat, _pauStreamReadBuff, dwRead, _panStreamPcmBuff, uDecodedBytes );
		} else {
			if( _bOpenAL ) {
				return;		// the source just runs dry; _StreamUpdate() sees the end
			}

			// Non-looping stream past its end: keep writing silence so stale
			// ring-buffer contents never replay before the stop lands.
			uDecodedBytes = 64 * poStream->uFrameBytes;
			fang_MemZero( _panStreamPcmBuff, uDecodedBytes );
		}

		if( uDecodedBytes == 0 ) {
			continue;
		}

		if( _bOpenAL ) {
			u32 uPart1 = FMATH_MIN( uDecodedBytes, poStream->uBufferBytes - poStream->uWriteOffset );
			fang_MemCopy( poStream->pauRing + poStream->uWriteOffset, _panStreamPcmBuff, uPart1 );
			if( uPart1 < uDecodedBytes ) {
				fang_MemCopy( poStream->pauRing, (u8 *)_panStreamPcmBuff + uPart1, uDecodedBytes - uPart1 );
			}
			poStream->uWriteOffset = ( poStream->uWriteOffset + uDecodedBytes ) % poStream->uBufferBytes;
			uAhead += uDecodedBytes;
			continue;
		}

		void *pvPart1, *pvPart2;
		DWORD dwPart1, dwPart2;
		HRESULT hr = poStream->poDSBuffer->Lock( poStream->uWriteOffset, uDecodedBytes, &pvPart1, &dwPart1, &pvPart2, &dwPart2, 0 );
		if( hr == DSERR_BUFFERLOST ) {
			poStream->poDSBuffer->Restore();
			hr = poStream->poDSBuffer->Lock( poStream->uWriteOffset, uDecodedBytes, &pvPart1, &dwPart1, &pvPart2, &dwPart2, 0 );
		}
		if( FAILED( hr ) ) {
			return;
		}
		fang_MemCopy( pvPart1, _panStreamPcmBuff, dwPart1 );
		if( pvPart2 ) {
			fang_MemCopy( pvPart2, (u8 *)_panStreamPcmBuff + dwPart1, dwPart2 );
		}
		poStream->poDSBuffer->Unlock( pvPart1, dwPart1, pvPart2, dwPart2 );

		poStream->uWriteOffset = ( poStream->uWriteOffset + uDecodedBytes ) % poStream->uBufferBytes;
		uAhead += uDecodedBytes;
	}
}

// Caller holds _oStreamLock.
static void _StreamUpdate( _PcStream_t *poStream ) {
	if( ! poStream->bIsActive || poStream->oeState != FAUDIO_STREAM_STATE_PLAYING ) {
		return;
	}

	if( _bOpenAL ) {
		if( ! poStream->uALSource ) {
			return;
		}
		u32 uRate = poStream->oHeader.WavFormat.WaveFormatEx.nSamplesPerSec;

		_StreamALUnqueue( poStream );

		ALint nOffset = 0;
		FDX8AL.alGetSourcei( poStream->uALSource, AL_SAMPLE_OFFSET, &nOffset );
		f32 fSecondsPlayed = (f32)( (f64)( poStream->uALFramesDone + (u32)FMATH_MAX( nOffset, 0 ) ) / (f64)uRate );
		if( fSecondsPlayed > poStream->fSecondsPlayed ) {
			poStream->fSecondsPlayed = fSecondsPlayed;
		}

		if( 0.0f <= poStream->fSecondsToPlay && poStream->fSecondsToPlay <= poStream->fSecondsPlayed ) {
			poStream->bReachedEnd = TRUE;
			return;
		}
		if( poStream->bEndOfData && ( _StreamRingPending( poStream ) == 0 ) && ( poStream->uALQueued == 0 ) ) {
			poStream->bReachedEnd = TRUE;	// played out (the header's length can run a little long)
			return;
		}

		u32 uAhead = _StreamRingPending( poStream ) + ( poStream->uALQueued * _STREAM_AL_BUFFER_FRAMES * poStream->uFrameBytes );
		_StreamFill( poStream, uAhead, fmath_FloatToU32( _STREAM_FILL_AHEAD_SECS * (f32)( uRate * poStream->uFrameBytes ) ) );
		_StreamALSubmit( poStream );

		// Start it, or restart it after an underrun (the queue holds only unplayed buffers).
		ALint nState = AL_STOPPED;
		FDX8AL.alGetSourcei( poStream->uALSource, AL_SOURCE_STATE, &nState );
		if( nState != AL_PLAYING && poStream->uALQueued ) {
			FDX8AL.alSourcePlay( poStream->uALSource );
		}
		return;
	}

	if( ! poStream->poDSBuffer ) {
		return;
	}

	DWORD dwPlay, dwWrite;
	if( FAILED( poStream->poDSBuffer->GetCurrentPosition( &dwPlay, &dwWrite ) ) ) {
		return;
	}

	// Progress in content seconds (the frequency factor is already reflected
	// in how fast the cursor moves, matching the Xbox's scaled seconds).
	u32 uAdvanced = ( dwPlay + poStream->uBufferBytes - poStream->uLastPlayOffset ) % poStream->uBufferBytes;
	poStream->uLastPlayOffset = dwPlay;
	poStream->uPlayedBytes += uAdvanced;
	poStream->fSecondsPlayed = (f32)( (f64)poStream->uPlayedBytes / (f64)( poStream->oHeader.WavFormat.WaveFormatEx.nSamplesPerSec * poStream->uFrameBytes ) );

	if( 0.0f <= poStream->fSecondsToPlay && poStream->fSecondsToPlay <= poStream->fSecondsPlayed ) {
		poStream->bReachedEnd = TRUE;
		return;
	}

	u32 uAhead = ( poStream->uWriteOffset + poStream->uBufferBytes - dwPlay ) % poStream->uBufferBytes;
	u32 uTarget = fmath_FloatToU32( _STREAM_FILL_AHEAD_SECS * (f32)( poStream->oHeader.WavFormat.WaveFormatEx.nSamplesPerSec * poStream->uFrameBytes ) );
	_StreamFill( poStream, uAhead, uTarget );
}

static DWORD WINAPI _StreamThreadProc( LPVOID ) {
	while( WaitForSingleObject( _hStreamThreadStop, _STREAM_THREAD_PERIOD_MS ) == WAIT_TIMEOUT ) {
		EnterCriticalSection( &_oStreamLock );
		for( u32 uIndex = 0; uIndex < _uMaxPcStreams; ++uIndex ) {
			_StreamUpdate( &_paoPcStreams[ uIndex ] );
		}
		LeaveCriticalSection( &_oStreamLock );
	}
	return 0;
}

static BOOL _StreamsInstall( u32 uMaxStreams ) {
	_uMaxPcStreams = 0;
	_ePauseLevelStreams = FAUDIO_PAUSE_LEVEL_NONE;

	// Largest block: stereo Xbox ADPCM, 72 bytes -> 64 frames of 16-bit stereo.
	_uStreamReadBuffBytes = 64 * 2 * 8;
	_pauStreamReadBuff = (u8 *)fres_AllocAndZero( _uStreamReadBuffBytes );
	_panStreamPcmBuff = (s16 *)fres_AllocAndZero( 64 * 2 * 8 * sizeof( s16 ) );
	_panStreamALBuff = (s16 *)fres_AllocAndZero( _STREAM_AL_BUFFER_FRAMES * 2 * sizeof( s16 ) );
	_paoPcStreams = (_PcStream_t *)fres_AllocAndZero( sizeof( _PcStream_t ) * uMaxStreams );
	_paoPcAudioStreams = fnew CFAudioStream[ uMaxStreams ];

	if( ! ( _pauStreamReadBuff && _panStreamPcmBuff && _panStreamALBuff && _paoPcStreams && _paoPcAudioStreams ) ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: Could not allocate %u streams; streaming disabled.\n", __LINE__, uMaxStreams );
		return FALSE;
	}

	for( u32 uIndex = 0; uIndex < uMaxStreams; ++uIndex ) {
		_paoPcStreams[ uIndex ].poAudioStream = &_paoPcAudioStreams[ uIndex ];
		_paoPcStreams[ uIndex ].hFile = INVALID_HANDLE_VALUE;
		_paoPcAudioStreams[ uIndex ].m_uData = (uintptr_t)&_paoPcStreams[ uIndex ];
	}

	InitializeCriticalSection( &_oStreamLock );
	_hStreamThreadStop = CreateEvent( NULL, TRUE, FALSE, NULL );
	_hStreamThread = CreateThread( NULL, 0, _StreamThreadProc, NULL, 0, NULL );
	if( ! _hStreamThread ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: Could not start the stream thread; streaming disabled.\n", __LINE__ );
		CloseHandle( _hStreamThreadStop );
		DeleteCriticalSection( &_oStreamLock );
		return FALSE;
	}
	SetThreadPriority( _hStreamThread, THREAD_PRIORITY_ABOVE_NORMAL );

	_uMaxPcStreams = uMaxStreams;
	return TRUE;
}

static void _StreamsUninstall( void ) {
	if( ! _uMaxPcStreams ) {
		return;
	}

	CFAudioStream::DestroyAll();

	SetEvent( _hStreamThreadStop );
	WaitForSingleObject( _hStreamThread, INFINITE );
	CloseHandle( _hStreamThread );
	CloseHandle( _hStreamThreadStop );
	DeleteCriticalSection( &_oStreamLock );

	if( _bOpenAL ) {
		for( u32 uIndex = 0; uIndex < _uMaxPcStreams; ++uIndex ) {
			_PcStream_t *poStream = &_paoPcStreams[ uIndex ];
			if( poStream->uALSource ) {
				FDX8AL.alSourceStop( poStream->uALSource );
				FDX8AL.alSourcei( poStream->uALSource, AL_BUFFER, 0 );
				FDX8AL.alDeleteSources( 1, &poStream->uALSource );
				FDX8AL.alDeleteBuffers( _STREAM_AL_BUFFERS, poStream->auALBuffers );
				poStream->uALSource = 0;
			}
		}
	}

	fdelete_array( _paoPcAudioStreams );
	_paoPcAudioStreams = NULL;
	_paoPcStreams = NULL;		// fres memory, released with the audio frame
	_uMaxPcStreams = 0;
}

// Main-thread work: master volume changes, stream ends and end-of-play callbacks.
static void _StreamsWork( void ) {
	if( ! _uMaxPcStreams ) {
		return;
	}

	u32 uIndex;

	EnterCriticalSection( &_oStreamLock );
	for( uIndex = 0; uIndex < _uMaxPcStreams; ++uIndex ) {
		_PcStream_t *poStream = &_paoPcStreams[ uIndex ];

		if( ! poStream->bIsActive ) {
			continue;
		}

		if( poStream->bTreatAsSfx ? FAudio_bMasterSfxVolChanged : FAudio_bMasterMusicVolChanged ) {
			_StreamApplyVolume( poStream );
		}

		if( poStream->bReachedEnd ) {
			poStream->bReachedEnd = FALSE;
			if( poStream->oeState == FAUDIO_STREAM_STATE_PLAYING ) {
				_StreamOutStop( poStream );
				poStream->oeState = FAUDIO_STREAM_STATE_STOPPED;
				poStream->bIsLooping = FALSE;
				poStream->bStopCallbackPending = TRUE;
			}
		}
	}
	LeaveCriticalSection( &_oStreamLock );

	// Callbacks run unlocked; they may destroy or restart streams.
	for( uIndex = 0; uIndex < _uMaxPcStreams; ++uIndex ) {
		_PcStream_t *poStream = &_paoPcStreams[ uIndex ];

		if( poStream->bIsActive && poStream->bStopCallbackPending ) {
			poStream->bStopCallbackPending = FALSE;
			if( poStream->pEndOfPlayCallback ) {
				poStream->pEndOfPlayCallback( poStream->poAudioStream );
			}
		}
	}
}

static BOOL _StreamOpenFile( _PcStream_t *poStream, cchar *pszName ) {
	char szPath[ MAX_PATH ];
	szPath[ 0 ] = 0;

	// Streams are loose files beside the master file (the Xbox build used the
	// game root, which this platform never sets).
	cchar *pszMaster = Fang_ConfigDefs.pszFile_MasterFilePathName;
	if( Fang_ConfigDefs.pszFile_GameRootPathName ) {
		fclib_strcpy( szPath, Fang_ConfigDefs.pszFile_GameRootPathName );
	} else if( pszMaster ) {
		cchar *pszSlash = NULL;
		for( cchar *p = pszMaster; *p; ++p ) {
			if( *p == '\\' || *p == '/' ) {
				pszSlash = p;
			}
		}
		if( pszSlash && (u32)( pszSlash - pszMaster + 1 ) < sizeof( szPath ) - 32 ) {
			fclib_strncpy( szPath, pszMaster, pszSlash - pszMaster + 1 );
			szPath[ pszSlash - pszMaster + 1 ] = 0;
		}
	}
	if( fclib_strlen( szPath ) + fclib_strlen( pszName ) + 5 >= sizeof( szPath ) ) {
		return FALSE;
	}
	fclib_strcat( szPath, pszName );
	fclib_strcat( szPath, ".wvs" );

	poStream->hFile = CreateFileA( szPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL );
	if( poStream->hFile == INVALID_HANDLE_VALUE ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: Could not open \"%s\" file !!!\n", __LINE__, szPath );
		return FALSE;
	}

	DWORD dwRead = 0;
	if( ! ReadFile( poStream->hFile, &poStream->oHeader, sizeof( poStream->oHeader ), &dwRead, NULL ) || dwRead != sizeof( poStream->oHeader ) ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: \"%s\" has no stream header !!!\n", __LINE__, szPath );
		return FALSE;
	}

	const WAVEFORMATEX *poWfx = &poStream->oHeader.WavFormat.WaveFormatEx;
	DWORD dwFileBytes = GetFileSize( poStream->hFile, NULL );

	if( ! _IsDecodableFormat( &poStream->oHeader.WavFormat ) || poWfx->nChannels > 2 || poWfx->nSamplesPerSec < 1000 || poWfx->nSamplesPerSec > 96000 ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: \"%s\" has unsupported format 0x%04x (%u ch, %u Hz) !!!\n", __LINE__, szPath, poWfx->wFormatTag, poWfx->nChannels, poWfx->nSamplesPerSec );
		return FALSE;
	}
	if( dwFileBytes < sizeof( poStream->oHeader ) ) {
		return FALSE;
	}
	// Trust the file over the header if they disagree.
	poStream->oHeader.nNumBytes = FMATH_MIN( poStream->oHeader.nNumBytes, (u32)( dwFileBytes - sizeof( poStream->oHeader ) ) );

	return TRUE;
}

CFAudioStream *CFAudioStream::Create( cchar *pszName, BOOL bWillBeUsedForMusic/*=TRUE*/ ) {
	if( ! FAudio_bModuleInstalled || ! _uMaxPcStreams ) {
		return NULL;
	}
	if( ! pszName ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: CFAudioStream::Create() failed !!!\n", __LINE__ );
		return NULL;
	}
	if( fclib_strlen( pszName ) > FAUDIO_MAX_ASSET_NAME_LENGTH ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: CFAudioStream::Create() failed. Stream name '%s' is longer than %u characters.\n", __LINE__, pszName, FAUDIO_MAX_ASSET_NAME_LENGTH );
		return NULL;
	}

	_PcStream_t *poStream = NULL;
	u32 uIndex;

	EnterCriticalSection( &_oStreamLock );
	for( uIndex = 0; uIndex < _uMaxPcStreams; ++uIndex ) {
		if( ! _paoPcStreams[ uIndex ].bIsActive ) {
			poStream = &_paoPcStreams[ uIndex ];
			break;
		}
	}
	LeaveCriticalSection( &_oStreamLock );

	if( ! poStream ) {
		DEVPRINTF( "[ FAUDIO ] Error %u: CFAudioStream::Create() failed - all %u streams in use !!!\n", __LINE__, _uMaxPcStreams );
		return NULL;
	}

	CFAudioStream *poAudioStream = poStream->poAudioStream;
	ALuint uALSource = poStream->uALSource;
	ALuint auALBuffers[ _STREAM_AL_BUFFERS ];
	fang_MemCopy( auALBuffers, poStream->auALBuffers, sizeof( auALBuffers ) );
	fang_MemZero( poStream, sizeof( *poStream ) );
	poStream->poAudioStream = poAudioStream;
	poStream->uALSource = uALSource;
	fang_MemCopy( poStream->auALBuffers, auALBuffers, sizeof( auALBuffers ) );
	poStream->hFile = INVALID_HANDLE_VALUE;

	if( ! _StreamOpenFile( poStream, pszName ) ) {
		if( poStream->hFile != INVALID_HANDLE_VALUE ) {
			CloseHandle( poStream->hFile );
			poStream->hFile = INVALID_HANDLE_VALUE;
		}
		return NULL;
	}

	const WAVEFORMATEX *poWfx = &poStream->oHeader.WavFormat.WaveFormatEx;
	poStream->uChannels = poWfx->nChannels;
	poStream->uFrameBytes = 2 * poWfx->nChannels;
	poStream->uBlockBytes = ( poWfx->wFormatTag == FDX8DATA_WAVEFORMATEX_ID_XBOX_ADPCM ) ? ( _XBADPCM_BLOCK_BYTES_PER_CHANNEL * poWfx->nChannels ) : 0;
	poStream->fLengthInSeconds = poStream->oHeader.fSecs;

	WAVEFORMATEX oPcm;
	fang_MemZero( &oPcm, sizeof( oPcm ) );
	oPcm.wFormatTag = WAVE_FORMAT_PCM;
	oPcm.nChannels = poWfx->nChannels;
	oPcm.nSamplesPerSec = poWfx->nSamplesPerSec;
	oPcm.wBitsPerSample = 16;
	oPcm.nBlockAlign = (WORD)poStream->uFrameBytes;
	oPcm.nAvgBytesPerSec = oPcm.nSamplesPerSec * oPcm.nBlockAlign;

	if( _bOpenAL ) {
		poStream->uBufferBytes = _STREAM_BUFFER_SECS * oPcm.nAvgBytesPerSec;
		poStream->pauRing = (u8 *)fang_Malloc( poStream->uBufferBytes, 0 );
		if( ! poStream->pauRing || ! _StreamALMakeSource( poStream ) ) {
			DEVPRINTF( "[ FAUDIO ] Error %u: OpenAL could not make stream '%s' !!!\n", __LINE__, pszName );
			if( poStream->pauRing ) {
				fang_Free( poStream->pauRing );
				poStream->pauRing = NULL;
			}
			CloseHandle( poStream->hFile );
			poStream->hFile = INVALID_HANDLE_VALUE;
			return NULL;
		}
		_StreamALReset( poStream );
	} else {
		DSBUFFERDESC oDesc;
		fang_MemZero( &oDesc, sizeof( oDesc ) );
		oDesc.dwSize = sizeof( oDesc );
		oDesc.dwFlags = DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLPAN | DSBCAPS_CTRLVOLUME | DSBCAPS_GLOBALFOCUS | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_LOCSOFTWARE;
		oDesc.dwBufferBytes = _STREAM_BUFFER_SECS * oPcm.nAvgBytesPerSec;
		oDesc.lpwfxFormat = &oPcm;

		if( FAILED( _poDS->CreateSoundBuffer( &oDesc, &poStream->poDSBuffer, NULL ) ) ) {
			DEVPRINTF( "[ FAUDIO ] Error %u: CreateSoundBuffer() failed for stream '%s' !!!\n", __LINE__, pszName );
			CloseHandle( poStream->hFile );
			poStream->hFile = INVALID_HANDLE_VALUE;
			return NULL;
		}
		poStream->uBufferBytes = oDesc.dwBufferBytes;
	}

	fclib_strncpy( poStream->szName, pszName, FAUDIO_MAX_ASSET_NAME_LENGTH );
	poStream->bTreatAsSfx = ! bWillBeUsedForMusic;
	poStream->fVolume = 1.0f;
	poStream->fPanLeftRight = 0.0f;
	poStream->fFrequencyFactor = 1.0f;
	poStream->ePauseLevel = FAUDIO_PAUSE_LEVEL_1;
	poStream->oeState = FAUDIO_STREAM_STATE_STOPPED;	// the header is already read

	_StreamApplyVolume( poStream );
	_StreamApplyPan( poStream );
	_StreamApplyFrequency( poStream );

	EnterCriticalSection( &_oStreamLock );
	poStream->bIsActive = TRUE;
	LeaveCriticalSection( &_oStreamLock );

	return poAudioStream;
}

void CFAudioStream::Destroy( void ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;

	if( ! poStream || ! poStream->bIsActive ) {
		return;
	}

	// Xbox parity: destroying a playing stream reports the end of play.
	if( poStream->oeState == FAUDIO_STREAM_STATE_PLAYING && poStream->pEndOfPlayCallback ) {
		CFAudioStream::FAudio_StreamEndOfPlayCallback_t *pCallback = poStream->pEndOfPlayCallback;
		poStream->pEndOfPlayCallback = NULL;
		pCallback( this );
	}

	EnterCriticalSection( &_oStreamLock );
	poStream->bIsActive = FALSE;
	if( poStream->poDSBuffer ) {
		poStream->poDSBuffer->Stop();
		FDX8_SAFE_RELEASE( poStream->poDSBuffer );
	}
	if( _bOpenAL ) {
		_StreamALReset( poStream );
	}
	if( poStream->pauRing ) {
		fang_Free( poStream->pauRing );
		poStream->pauRing = NULL;
	}
	if( poStream->hFile != INVALID_HANDLE_VALUE ) {
		CloseHandle( poStream->hFile );
		poStream->hFile = INVALID_HANDLE_VALUE;
	}
	poStream->oeState = FAUDIO_STREAM_STATE_NONE;
	LeaveCriticalSection( &_oStreamLock );
}

void CFAudioStream::DestroyAll( void ) {
	for( u32 uIndex = 0; uIndex < _uMaxPcStreams; ++uIndex ) {
		if( _paoPcStreams[ uIndex ].bIsActive ) {
			_paoPcStreams[ uIndex ].poAudioStream->Destroy();
		}
	}
}

void CFAudioStream::SetVolume( f32 fVolume ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;
	if( ! poStream->bIsActive || fVolume == poStream->fVolume ) {
		return;
	}
	poStream->fVolume = fVolume;
	_StreamApplyVolume( poStream );
}

void CFAudioStream::SetPan( f32 fPanLeftRight ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;
	if( ! poStream->bIsActive || fPanLeftRight == poStream->fPanLeftRight ) {
		return;
	}
	poStream->fPanLeftRight = fPanLeftRight;
	_StreamApplyPan( poStream );
}

void CFAudioStream::SetEndOfPlayCallback( FAudio_StreamEndOfPlayCallback_t *pEndOfPlayCallback ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;
	if( poStream->bIsActive ) {
		poStream->pEndOfPlayCallback = pEndOfPlayCallback;
	}
}

void CFAudioStream::SetFrequencyFactor( f32 fFrequencyFactor ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;
	if( ! poStream->bIsActive || fFrequencyFactor == poStream->fFrequencyFactor ) {
		return;
	}
	poStream->fFrequencyFactor = fFrequencyFactor;
	_StreamApplyFrequency( poStream );
}

void CFAudioStream::Play( u32 uLoops /* = 1 */ ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;

	if( ! poStream->bIsActive ||
		poStream->oeState == FAUDIO_STREAM_STATE_PLAYING ||
		poStream->oeState == FAUDIO_STREAM_STATE_ERROR ||
		poStream->oeState == FAUDIO_STREAM_STATE_CREATING ) {
		return;
	}

	EnterCriticalSection( &_oStreamLock );

	if( uLoops ) {
		poStream->bIsLooping = ( 1 < uLoops );
		poStream->fSecondsToPlay = poStream->fLengthInSeconds * (f32)uLoops;
	} else {
		poStream->bIsLooping = TRUE;
		poStream->fSecondsToPlay = FAUDIO_UNLIMITED_SECONDS;
	}

	if( _bOpenAL ) {
		_StreamALReset( poStream );		// restart from the top, whatever state it was in
	} else if( poStream->oeState == FAUDIO_STREAM_STATE_PAUSED ) {
		// Play() on a paused stream restarts it from the top.
		poStream->poDSBuffer->Stop();
	}

	// Start from the top of the file with a primed buffer.
	_StreamSeekToStart( poStream );
	poStream->bEndOfData = FALSE;
	poStream->bReachedEnd = FALSE;
	poStream->bStopCallbackPending = FALSE;
	poStream->uWriteOffset = 0;
	poStream->uLastPlayOffset = 0;
	poStream->uPlayedBytes = 0;
	poStream->fSecondsPlayed = 0.0f;
	if( ! _bOpenAL ) {
		poStream->poDSBuffer->SetCurrentPosition( 0 );
	}
	_StreamFill( poStream, 0, fmath_FloatToU32( _STREAM_FILL_AHEAD_SECS * (f32)( poStream->oHeader.WavFormat.WaveFormatEx.nSamplesPerSec * poStream->uFrameBytes ) ) );

	_StreamApplyVolume( poStream );
	if( _bOpenAL ) {
		_StreamALSubmit( poStream );
		FDX8AL.alGetError();
		FDX8AL.alSourcePlay( poStream->uALSource );
		poStream->oeState = ( FDX8AL.alGetError() == AL_NO_ERROR ) ? FAUDIO_STREAM_STATE_PLAYING : FAUDIO_STREAM_STATE_ERROR;
	} else if( FAILED( poStream->poDSBuffer->Play( 0, 0, DSBPLAY_LOOPING ) ) ) {
		poStream->oeState = FAUDIO_STREAM_STATE_ERROR;
	} else {
		poStream->oeState = FAUDIO_STREAM_STATE_PLAYING;
	}

	LeaveCriticalSection( &_oStreamLock );
}

void CFAudioStream::Pause( BOOL bEnabled ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;

	if( ! poStream->bIsActive ) {
		return;
	}

	EnterCriticalSection( &_oStreamLock );
	if( bEnabled ) {
		if( poStream->oeState == FAUDIO_STREAM_STATE_PLAYING ) {
			_StreamOutStop( poStream );
			poStream->oeState = FAUDIO_STREAM_STATE_PAUSED;
		}
	} else if( _bOpenAL ) {
		if( poStream->oeState == FAUDIO_STREAM_STATE_PAUSED ) {
			// Drop what it finished first: a source that ran dry before the
			// pause would otherwise play its whole queue again.
			_StreamALUnqueue( poStream );
			if( poStream->uALQueued ) {
				FDX8AL.alSourcePlay( poStream->uALSource );
			}
			poStream->oeState = FAUDIO_STREAM_STATE_PLAYING;
		}
	} else {
		if( poStream->oeState == FAUDIO_STREAM_STATE_PAUSED ) {
			DWORD dwPlay, dwWrite;
			poStream->poDSBuffer->GetCurrentPosition( &dwPlay, &dwWrite );
			poStream->uLastPlayOffset = dwPlay;
			poStream->poDSBuffer->Play( 0, 0, DSBPLAY_LOOPING );
			poStream->oeState = FAUDIO_STREAM_STATE_PLAYING;
		}
	}
	LeaveCriticalSection( &_oStreamLock );
}

void CFAudioStream::Stop( BOOL bAfterCurrentLoop ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;

	if( ! poStream->bIsActive ||
		poStream->oeState == FAUDIO_STREAM_STATE_STOPPED ||
		poStream->oeState == FAUDIO_STREAM_STATE_ERROR ||
		poStream->oeState == FAUDIO_STREAM_STATE_CREATING ) {
		return;
	}

	EnterCriticalSection( &_oStreamLock );
	poStream->bIsLooping = FALSE;

	if( ! bAfterCurrentLoop ) {
		_StreamOutStop( poStream );
		poStream->oeState = FAUDIO_STREAM_STATE_STOPPED;
		poStream->bStopCallbackPending = TRUE;	// delivered by faudio_Work(), as on Xbox
	} else if( poStream->fLengthInSeconds > 0.0f ) {
		poStream->fSecondsToPlay = ( poStream->fLengthInSeconds * (f32)( (u32)( poStream->fSecondsPlayed / poStream->fLengthInSeconds ) ) ) + poStream->fLengthInSeconds;
	}
	LeaveCriticalSection( &_oStreamLock );
}

FAudio_StreamState_e CFAudioStream::GetState( void ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;
	return poStream->bIsActive ? poStream->oeState : FAUDIO_STREAM_STATE_ERROR;
}

CFAudioStream *CFAudioStream::GetStream( u32 uStreamIdx ) {
	if( uStreamIdx < _uMaxPcStreams ) {
		return _paoPcStreams[ uStreamIdx ].poAudioStream;
	}
	return NULL;
}

f32 CFAudioStream::GetSecondsPlayed( void ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;
	return poStream->fSecondsPlayed;
}

f32 CFAudioStream::GetSecondsToPlay( void ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;
	return poStream->fSecondsToPlay;
}

FAudio_PauseLevel_e CFAudioStream::SetGlobalPauseLevel( FAudio_PauseLevel_e eNewPauseLevel ) {
	if( ! FAudio_bModuleInstalled ) {
		return FAUDIO_PAUSE_LEVEL_NONE;
	}

	FAudio_PauseLevel_e eOldPauseLevel = _ePauseLevelStreams;

	for( u32 uIndex = 0; uIndex < _uMaxPcStreams; ++uIndex ) {
		_PcStream_t *poStream = &_paoPcStreams[ uIndex ];
		if( ! poStream->bIsActive ) {
			continue;
		}
		if( poStream->ePauseLevel <= eNewPauseLevel ) {
			poStream->poAudioStream->Pause( TRUE );
			poStream->bIgnoreInPauseMode = TRUE;
		} else if( poStream->bIgnoreInPauseMode ) {
			poStream->poAudioStream->Pause( FALSE );
			poStream->bIgnoreInPauseMode = FALSE;
		}
	}
	_ePauseLevelStreams = eNewPauseLevel;

	return eOldPauseLevel;
}

FAudio_PauseLevel_e CFAudioStream::GetGlobalPauseLevel( void ) {
	return FAudio_bModuleInstalled ? _ePauseLevelStreams : FAUDIO_PAUSE_LEVEL_NONE;
}

FAudio_PauseLevel_e CFAudioStream::GetPauseLevel( void ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;
	return poStream->ePauseLevel;
}

void CFAudioStream::SetPauseLevel( FAudio_PauseLevel_e eNewPauseLevel ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;
	poStream->ePauseLevel = eNewPauseLevel;
}

u32 CFAudioStream::GetNumActive( void ) {
	u32 uCount = 0;
	for( u32 uIndex = 0; uIndex < _uMaxPcStreams; ++uIndex ) {
		if( _paoPcStreams[ uIndex ].bIsActive ) {
			++uCount;
		}
	}
	return uCount;
}

cchar *CFAudioStream::GetName( void ) {
	_PcStream_t *poStream = (_PcStream_t *)m_uData;
	return poStream->szName;
}

cchar *CFAudioStream::GetName( u32 uIndex ) {
	u32 uCount = 0;
	for( u32 uTemp = 0; uTemp < _uMaxPcStreams; ++uTemp ) {
		if( _paoPcStreams[ uTemp ].bIsActive ) {
			if( uCount == uIndex ) {
				return _paoPcStreams[ uTemp ].szName;
			}
			++uCount;
		}
	}
	return NULL;
}
