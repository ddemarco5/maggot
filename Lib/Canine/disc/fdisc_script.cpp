//////////////////////////////////////////////////////////////////////////////////////
// fdisc_script.cpp - Canine description of the compiled scripts as they are on the disc.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdisc_script.h"

#include <cstring>
#include <span>


bool fdisc_ReadScript( const FDiscView &File, FDiscScript *pScript ) {
	constexpr size_t nCellBytes = sizeof( uint32_t );

	const auto *pHeader = File.Get<FDiscScriptHeader>( 0 );
	if( !pHeader || pHeader->nMagic != FDISC_SCRIPT_MAGIC || pHeader->nFileVersion != FDISC_SCRIPT_VERSION ||
		pHeader->nFunctionBytes != sizeof( FDiscScriptFunction ) ) {
		return false;
	}

	if( !(pHeader->nFlags & FDISC_SCRIPT_FLAG_PACKED) || pHeader->nMainAddress != -1 ||
		pHeader->nLibraries || pHeader->nPublicVariables || pHeader->nTags ) {
		return false;
	}

	const auto FindFunctions = [&]( uint32_t nOffset, uint16_t nFunctions ) {
		const auto *pFunctions = File.GetArray<FDiscScriptFunction>( nOffset, nFunctions );
		if( pFunctions ) {
			for( const FDiscScriptFunction &Function : std::span( pFunctions, nFunctions ) ) {
				if( !std::memchr( Function.szName, 0, sizeof( Function.szName ) ) ) {
					pFunctions = nullptr;
					break;
				}
			}
		}
		return pFunctions;
	};

	const auto *pPublics = FindFunctions( pHeader->nPublicsOffset, pHeader->nPublics );
	const auto *pNatives = FindFunctions( pHeader->nNativesOffset, pHeader->nNatives );
	if( !pPublics || !pNatives ) {
		return false;
	}

	const size_t nCode = pHeader->nCodeOffset;
	const size_t nData = pHeader->nDataOffset;
	const size_t nHeap = pHeader->nHeapOffset;
	const size_t nStackTop = pHeader->nStackTopOffset;
	if( nCode > nData || nData > nHeap || nHeap >= nStackTop || nCode > pHeader->nBytes ||
		(nData - nCode) % nCellBytes || (nHeap - nData) % nCellBytes || (nStackTop - nHeap) % nCellBytes ) {
		return false;
	}

	// A cell takes at least 1 byte. Without this check, a small damaged file could ask for
	// any amount of memory.
	const size_t nPackedBytes = pHeader->nBytes - nCode;
	const auto *pPacked = File.GetArray<uint8_t>( nCode, nPackedBytes );
	if( !pPacked || (nHeap - nCode) / nCellBytes > nPackedBytes ) {
		return false;
	}

	*pScript = { pHeader, pPublics, pNatives, pPacked, nPackedBytes,
		(nData - nCode) / nCellBytes, (nHeap - nData) / nCellBytes, nStackTop - nHeap };
	return true;
}


bool fdisc_UnpackScript( const FDiscScript &Script, uint32_t *pnCells ) {
	constexpr int nMaxCellBytes = 5;

	const size_t nCells = Script.nCodeCells + Script.nDataCells;
	size_t nCell = 0;
	size_t nByte = 0;

	while( nByte < Script.nPackedBytes ) {
		if( nCell == nCells ) {
			return false;
		}

		uint32_t nValue = (Script.pPacked[nByte] & 0x40) ? ~0u : 0u;
		for( int i = 0; ; ++i ) {
			if( i == nMaxCellBytes || nByte == Script.nPackedBytes ) {
				return false;
			}

			const uint8_t nPacked = Script.pPacked[nByte++];
			nValue = (nValue << 7) | (nPacked & 0x7f);
			if( !(nPacked & 0x80) ) {
				break;
			}
		}
		pnCells[nCell++] = nValue;
	}

	return nCell == nCells;
}
