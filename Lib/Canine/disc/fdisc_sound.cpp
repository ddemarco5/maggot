//////////////////////////////////////////////////////////////////////////////////////
// fdisc_sound.cpp - Canine description of the sound banks as they are on the disc.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdisc_sound.h"

#include <cstring>
#include <span>


bool fdisc_ReadWaveBank( const FDiscView &File, FDiscWaveBank *pBank ) {
	const auto *pHeader = File.Get<FDiscWaveBankHeader>( 0 );
	if( !pHeader || !std::memchr( pHeader->szName, 0, sizeof( pHeader->szName ) ) ) {
		return false;
	}

	const size_t nWaves = pHeader->nWaves;
	const auto *pWaves = File.GetArray<FDiscWave>( sizeof( FDiscWaveBankHeader ), nWaves );
	if( nWaves == 0 || !pWaves ) {
		return false;
	}

	const size_t nFormatsOffset = sizeof( FDiscWaveBankHeader ) + nWaves * sizeof( FDiscWave );
	const auto *pFormats = File.GetArray<FDiscWaveFormat>( nFormatsOffset, nWaves );
	if( !pFormats ) {
		return false;
	}

	const size_t nSoundOffset = nFormatsOffset + nWaves * sizeof( FDiscWaveFormat );
	const size_t nSoundBytes = File.GetBytes() - nSoundOffset;

	// Waves don't share sound, so together they can't be larger than all of it. Without this
	// check, a small damaged file could take any amount of memory once it's decoded.
	size_t nBytesLeft = nSoundBytes;
	for( const FDiscWave &Wave : std::span( pWaves, nWaves ) ) {
		if( !std::memchr( Wave.szName, 0, sizeof( Wave.szName ) ) || Wave.nIndex != &Wave - pWaves ||
			Wave.nOffset > nSoundBytes || Wave.nBytes > nSoundBytes - Wave.nOffset || Wave.nBytes > nBytesLeft ) {
			return false;
		}
		nBytesLeft -= Wave.nBytes;
	}

	*pBank = { pHeader, pWaves, pFormats, File.GetArray<uint8_t>( nSoundOffset, nSoundBytes ) };
	return true;
}


bool fdisc_ReadEffectBank( const FDiscView &File, FDiscEffectBank *pBank ) {
	const auto *pHeader = File.Get<FDiscEffectBankHeader>( 0 );
	if( !pHeader ) {
		return false;
	}

	const auto *pEffects = File.GetArray<FDiscEffect>( pHeader->nEffectsOffset, pHeader->nEffects );
	if( !pEffects ) {
		return false;
	}

	size_t nCommands = 0;
	size_t nTextBytes = 0;

	// Much more than any name needs. Keeps a damaged file from looking enormous.
	constexpr size_t nMaxNameBytes = 256;

	const auto CheckName = [&]( uint32_t nOffset ) {
		const char *pszName = File.Get<char>( nOffset );
		if( !pszName ) {
			return false;
		}
		const size_t nBytesToEnd = File.GetBytes() - nOffset;
		const size_t nMaxBytes = nBytesToEnd < nMaxNameBytes ? nBytesToEnd : nMaxNameBytes;
		const void *pEnd = std::memchr( pszName, 0, nMaxBytes );
		if( !pEnd ) {
			return false;
		}
		nTextBytes += (const char *)pEnd - pszName + 1;
		return true;
	};

	if( !CheckName( pHeader->nWaveBankNameOffset ) ) {
		return false;
	}

	for( const FDiscEffect &Effect : std::span( pEffects, pHeader->nEffects ) ) {
		const auto *pCommands = File.GetArray<FDiscEffectCommand>( Effect.nCommandsOffset, Effect.nCommands );
		if( !CheckName( Effect.nNameOffset ) || Effect.nCommands == 0 || !pCommands ) {
			return false;
		}

		// Effects don't share commands, so together they have to fit in the file.
		nCommands += Effect.nCommands;
		if( nCommands > File.GetBytes() / sizeof( FDiscEffectCommand ) ) {
			return false;
		}

		for( const FDiscEffectCommand &Command : std::span( pCommands, Effect.nCommands ) ) {
			const auto *pPlay = File.Get<FDiscEffectPlay>( Command.nOffset );
			if( Command.nType != FDISC_EFFECT_PLAY || !pPlay || !CheckName( pPlay->nWaveNameOffset ) ) {
				return false;
			}
		}
	}

	*pBank = { pHeader, pEffects, nCommands, nTextBytes };
	return true;
}
