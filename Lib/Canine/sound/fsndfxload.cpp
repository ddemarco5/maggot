//////////////////////////////////////////////////////////////////////////////////////
// fsndfxload.cpp - Canine loading of sound effect banks: from the file to the engine's structs.
//
// TODO: Port the rest of Lib/Fang2/fsndfx.cpp to Canine, which plays the effects. Its
// _ResLoadCreate calls this file, and then loads the wave bank and looks up the waves.
//////////////////////////////////////////////////////////////////////////////////////

#include "fsndfxload.h"

#include <cstring>

#include "fdisc_sound.h"
#include "fres.h"


static_assert( FDATA_SFXBANK_CMD_TYPE_PLAY == FDISC_EFFECT_PLAY && FDATA_SFXBANK_CMD_TYPE_COUNT == 1,
			   "fdisc_sound.h is wrong" );


FData_SFxBank_Header_t *fsndfxload_Build( const FDiscView &File, cchar *pszResName ) {
	FDiscEffectBank Disc;
	if( !fdisc_ReadEffectBank( File, &Disc ) ) {
		DEVPRINTF( "fsndfxload_Build(): '%s' is damaged.\n", pszResName );
		return NULL;
	}

	// The structs with pointers go first, so that all of them are aligned.
	const u32 nEffects = Disc.pHeader->nEffects;
	const size_t nBytes = sizeof( FData_SFxBank_Header_t ) +
						  nEffects * sizeof( FData_SFxBank_Seq_t ) +
						  Disc.nCommands * (sizeof( FData_SFxBank_Cmd_t ) + sizeof( FData_SFxBank_PlayCmd_t )) +
						  Disc.nTextBytes;

	FData_SFxBank_Header_t *pBank = (FData_SFxBank_Header_t *)fres_AlignedAllocAndZero( (u32)nBytes, alignof( FData_SFxBank_Header_t ) );
	if( !pBank ) {
		DEVPRINTF( "fsndfxload_Build(): Not enough memory for '%s'.\n", pszResName );
		return NULL;
	}

	FData_SFxBank_Seq_t *pSeq = (FData_SFxBank_Seq_t *)(pBank + 1);
	FData_SFxBank_Cmd_t *pCmd = (FData_SFxBank_Cmd_t *)(pSeq + nEffects);
	FData_SFxBank_PlayCmd_t *pPlay = (FData_SFxBank_PlayCmd_t *)(pCmd + Disc.nCommands);
	char *pszText = (char *)(pPlay + Disc.nCommands);

	const auto CopyName = [&]( uint32_t nOffset ) {
		const char *pszFrom = File.Get<char>( nOffset );
		const size_t nNameBytes = std::strlen( pszFrom ) + 1;
		char *pszTo = pszText;
		std::memcpy( pszTo, pszFrom, nNameBytes );
		pszText += nNameBytes;
		return (cchar *)pszTo;
	};

	pBank->pszBankName = CopyName( Disc.pHeader->nWaveBankNameOffset );
	pBank->nNumSFx = nEffects;
	pBank->paSeqs = pSeq;

	for( u32 i = 0; i < nEffects; i++, pSeq++ ) {
		const FDiscEffect &Effect = Disc.pEffects[i];
		pSeq->pszName = CopyName( Effect.nNameOffset );
		pSeq->nNumCmds = Effect.nCommands;
		pSeq->paCmds = pCmd;

		const auto *pDiscCmd = File.GetArray<FDiscEffectCommand>( Effect.nCommandsOffset, Effect.nCommands );
		for( u32 j = 0; j < Effect.nCommands; j++, pCmd++, pPlay++ ) {
			const auto *pDiscPlay = File.Get<FDiscEffectPlay>( pDiscCmd[j].nOffset );
			pCmd->nCmdType = FDATA_SFXBANK_CMD_TYPE_PLAY;
			pCmd->pCmdData = pPlay;
			pPlay->pszWavName = CopyName( pDiscPlay->nWaveNameOffset );
			pPlay->nLoops = pDiscPlay->nLoops;
			pPlay->fUnitVolume = pDiscPlay->fVolume;
			pPlay->fFrequencyFactor = pDiscPlay->fPitch;
		}
	}

	return pBank;
}
