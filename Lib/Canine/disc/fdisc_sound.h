//////////////////////////////////////////////////////////////////////////////////////
// fdisc_sound.h - Canine description of the sound banks as they are on the disc.
//
// A wave bank (.wvb) holds recordings. After the header come all the waves, then the
// format of each wave, and then the sound data.
//
// An effect bank (.sfb) holds the sounds that the game asks for by name. An effect is a
// list of commands, and the only kind of command plays a wave. The header names the wave
// bank with all the waves that the effects use.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDISC_SOUND_H_
#define _FDISC_SOUND_H_ 1

#include "fdisc_view.h"


struct FDiscWaveBankHeader {
	char szName[12];
	uint32_t nWaves;
	uint32_t anMemoryPointers[3];		// Only used in memory
	uint32_t nDataBytes;				// All that follows the waves, so with the formats
};

struct FDiscWave {
	char szName[12];
	uint32_t nBytes;
	uint32_t nOffset;					// From the start of the sound data
	uint32_t nMemoryBank;				// Only used in memory
	uint32_t nIndex;
	float fSeconds;
	uint16_t nChannels;
	uint16_t nFlags;
	float fHertz;
};

struct FDiscWaveFormat {
	uint16_t nFormat;
	uint16_t nChannels;
	uint32_t nHertz;
	uint32_t nBytesPerSecond;
	uint16_t nBlockBytes;
	uint16_t nBitsPerSample;
	uint16_t nExtraBytes;
	uint16_t nSamplesPerBlock;
};

static_assert( offsetof( FDiscWaveBankHeader, nDataBytes ) == 28, "wrong disc layout" );
static_assert( sizeof( FDiscWaveBankHeader ) == 32, "wrong disc layout" );
static_assert( offsetof( FDiscWave, nIndex ) == 24, "wrong disc layout" );
static_assert( sizeof( FDiscWave ) == 40, "wrong disc layout" );
static_assert( sizeof( FDiscWaveFormat ) == 20, "wrong disc layout" );


struct FDiscWaveBank {
	const FDiscWaveBankHeader *pHeader;
	const FDiscWave *pWaves;
	const FDiscWaveFormat *pFormats;	// One for each wave
	const uint8_t *pSound;
};

// Finds the parts of a wave bank. Returns false if one of them isn't all there, or if a
// wave's sound isn't. Doesn't check that the formats are ones that can be played.
extern bool fdisc_ReadWaveBank( const FDiscView &File, FDiscWaveBank *pBank );


enum {
	FDISC_EFFECT_PLAY = 0				// The command is an FDiscEffectPlay
};

struct FDiscEffectBankHeader {
	uint32_t nWaveBankNameOffset;
	uint32_t nMemoryWaveBank;			// Only used in memory
	uint32_t nEffects;
	uint32_t nEffectsOffset;			// To nEffects of FDiscEffect
	uint32_t nMemoryKey;				// Only used in memory
};

struct FDiscEffect {
	uint32_t nNameOffset;
	uint32_t nCommands;
	uint32_t nCommandsOffset;			// To nCommands of FDiscEffectCommand
	uint32_t nMemoryHandle;				// Only used in memory
};

struct FDiscEffectCommand {
	uint32_t nType;
	uint32_t nOffset;
};

struct FDiscEffectPlay {
	uint32_t nWaveNameOffset;
	uint32_t nMemoryWave;				// Only used in memory
	uint32_t nLoops;
	float fVolume;
	float fPitch;
};

static_assert( sizeof( FDiscEffectBankHeader ) == 20, "wrong disc layout" );
static_assert( sizeof( FDiscEffect ) == 16, "wrong disc layout" );
static_assert( sizeof( FDiscEffectCommand ) == 8, "wrong disc layout" );
static_assert( sizeof( FDiscEffectPlay ) == 20, "wrong disc layout" );


struct FDiscEffectBank {
	const FDiscEffectBankHeader *pHeader;
	const FDiscEffect *pEffects;
	size_t nCommands;					// Of all effects together
	size_t nTextBytes;					// Of all names together, with a 0 after each
};

// Finds the parts of an effect bank. Returns false if any of it isn't all there, or if an
// effect has no commands, or one of an unknown type. After that, everything that the file
// refers to can be looked up without more checks.
extern bool fdisc_ReadEffectBank( const FDiscView &File, FDiscEffectBank *pBank );

#endif
