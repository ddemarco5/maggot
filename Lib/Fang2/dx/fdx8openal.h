//////////////////////////////////////////////////////////////////////////////////////
// fdx8openal.h - PC port: OpenAL Soft output for the PC audio driver.
//
// fdx8audio.cpp plays through either DirectSound (the original PC path, kept as
// "Classic") or OpenAL Soft, which adds 5.1/7.1 surround and HRTF for
// headphones and has EFX reverb for later. This file owns the library: it loads
// soft_oal.dll at run time (see port/openal/README.md), resolves the entry
// points into FDX8AL, and opens the device in the output mode asked for. The
// driver calls FDX8AL.alXxx() directly.
//////////////////////////////////////////////////////////////////////////////////////
#ifndef _FDX8OPENAL_H_
#define _FDX8OPENAL_H_ 1

#include "fang.h"

#define AL_NO_PROTOTYPES
#define ALC_NO_PROTOTYPES
#include <AL/al.h>
#include <AL/alc.h>
#include <AL/alext.h>

// The output modes, FAUDIO_OUTPUT_*, are in fang.h with the setting.

typedef struct {
	LPALGETERROR				alGetError;
	LPALGETSTRING				alGetString;
	LPALISEXTENSIONPRESENT		alIsExtensionPresent;
	LPALGETPROCADDRESS			alGetProcAddress;
	LPALDISTANCEMODEL			alDistanceModel;
	LPALDOPPLERFACTOR			alDopplerFactor;
	LPALSPEEDOFSOUND			alSpeedOfSound;
	LPALLISTENERF				alListenerf;
	LPALLISTENER3F				alListener3f;
	LPALLISTENERFV				alListenerfv;
	LPALGENSOURCES				alGenSources;
	LPALDELETESOURCES			alDeleteSources;
	LPALSOURCEF					alSourcef;
	LPALSOURCE3F				alSource3f;
	LPALSOURCEI					alSourcei;
	LPALGETSOURCEI				alGetSourcei;
	LPALGETSOURCEF				alGetSourcef;
	LPALSOURCEPLAY				alSourcePlay;
	LPALSOURCESTOP				alSourceStop;
	LPALSOURCEPAUSE				alSourcePause;
	LPALSOURCEREWIND			alSourceRewind;
	LPALSOURCEQUEUEBUFFERS		alSourceQueueBuffers;
	LPALSOURCEUNQUEUEBUFFERS	alSourceUnqueueBuffers;
	LPALGENBUFFERS				alGenBuffers;
	LPALDELETEBUFFERS			alDeleteBuffers;
	LPALBUFFERDATA				alBufferData;

	LPALCOPENDEVICE				alcOpenDevice;
	LPALCCLOSEDEVICE			alcCloseDevice;
	LPALCCREATECONTEXT			alcCreateContext;
	LPALCDESTROYCONTEXT			alcDestroyContext;
	LPALCMAKECONTEXTCURRENT		alcMakeContextCurrent;
	LPALCGETERROR				alcGetError;
	LPALCISEXTENSIONPRESENT		alcIsExtensionPresent;
	LPALCGETSTRING				alcGetString;
	LPALCGETINTEGERV			alcGetIntegerv;
} FDX8OpenAL_t;

extern FDX8OpenAL_t FDX8AL;

// Loads soft_oal.dll and opens the default device in nOutput (one of
// FAUDIO_OUTPUT_AUTO..FAUDIO_OUTPUT_SURROUND_7_1), with room for at least
// uMonoSources + uStereoSources playing at once. FALSE (and everything
// released) if any step fails - the caller falls back to DirectSound.
extern BOOL fdx8openal_Open( u32 nOutput, u32 uMonoSources, u32 uStereoSources );
extern void fdx8openal_Close( void );
extern BOOL fdx8openal_IsOpen( void );

// TRUE if the context has AL_SOFT_direct_channels / AL_SOFT_source_spatialize.
extern BOOL fdx8openal_HasDirectChannels( void );
extern BOOL fdx8openal_HasSpatialize( void );

// Human-readable name of the output actually in use ("5.1 surround", "headphones (HRTF)" ...).
extern cchar *fdx8openal_GetOutputDescription( void );

#endif
