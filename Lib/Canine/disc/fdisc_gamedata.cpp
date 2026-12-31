//////////////////////////////////////////////////////////////////////////////////////
// fdisc_gamedata.cpp - Canine description of game data (.csv) as it is on the disc.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdisc_gamedata.h"

#include <algorithm>
#include <cstring>
#include <span>


namespace {

// nLength characters of nCharBytes each, none of them 0, and then a 0. Read as bytes,
// because wide text isn't always aligned.
bool IsTextThere( const FDiscView &File, uint32_t nOffset, uint32_t nLength, size_t nCharBytes ) {
	const uint64_t nBytes = ( uint64_t( nLength ) + 1 ) * nCharBytes;
	if( nBytes > SIZE_MAX ) {
		return false;
	}

	const auto *pText = File.GetArray<uint8_t>( nOffset, size_t( nBytes ) );
	if( !pText ) {
		return false;
	}

	if( nCharBytes == 1 ) {
		return std::memchr( pText, 0, size_t( nBytes ) ) == pText + nLength;
	}

	for( uint32_t i = 0; i <= nLength; i++ ) {
		uint16_t nChar;
		std::memcpy( &nChar, pText + size_t( i ) * 2, 2 );
		if( nChar == 0 ) {
			return i == nLength;
		}
	}

	return false;
}

bool IsFieldGood( const FDiscView &File, const FDiscGameDataField &Field ) {
	switch( Field.nType ) {
		case FDISC_GAMEDATA_TEXT:
			return IsTextThere( File, Field.nTextOffset, Field.nTextLength, 1 );

		case FDISC_GAMEDATA_NUMBER:
			return true;

		case FDISC_GAMEDATA_WIDE_TEXT:
			return IsTextThere( File, Field.nTextOffset, Field.nTextLength, 2 );

		default:
			return false;
	}
}

}


bool fdisc_CheckGameData( const FDiscView &File ) {
	const auto *pData = File.Get<FDiscGameData>( 0 );

	// A table finds its way back to the header by assuming the tables come right after it.
	if( !pData || pData->nTablesOffset != sizeof( FDiscGameData ) ) {
		return false;
	}

	const auto *pTables = File.GetArray<FDiscGameDataTable>( pData->nTablesOffset, pData->nTables );
	if( !pTables ) {
		return false;
	}

	for( uint32_t i = 0; i < pData->nTables; i++ ) {
		const FDiscGameDataTable &Table = pTables[i];
		if( Table.nIndex != i || !IsTextThere( File, Table.nNameOffset, Table.nNameLength, 1 ) ) {
			return false;
		}

		const auto *pFields = File.GetArray<FDiscGameDataField>( Table.nFieldsOffset, Table.nFields );
		if( !pFields ) {
			return false;
		}

		const bool bAllGood = std::ranges::all_of( std::span( pFields, Table.nFields ), [&]( const FDiscGameDataField &Field ) {
			return IsFieldGood( File, Field );
		} );
		if( !bAllGood ) {
			return false;
		}
	}

	return true;
}
