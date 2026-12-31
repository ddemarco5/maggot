//////////////////////////////////////////////////////////////////////////////////////
// fdisc_gamedata.h - Canine description of game data (.csv) as it is on the disc.
//
// Game data is a list of named tables. A table is a row of fields, and each field is a
// number or some text. The same table name can be used more than once. On the disc
// it's either a file of its own or part of a world file, where every object that has
// settings carries a small one.
//
// It holds no pointers, so it can be used where it was loaded. Check it once with
// fdisc_CheckGameData, and then use the functions at the end.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDISC_GAMEDATA_H_
#define _FDISC_GAMEDATA_H_ 1

#include "fdisc_view.h"


// Offsets are from the start of this header, also inside a world file. The tables come
// straight after it.
struct FDiscGameData {
	uint32_t nBytes;			// Everything, with this header
	uint32_t nTables;
	uint32_t nTablesOffset;		// To nTables of FDiscGameDataTable
	uint32_t nMemoryFlags;		// 0 on the disc. Free for the program to use once loaded
};

struct FDiscGameDataTable {
	uint32_t nNameOffset;		// Lower case, ends with a 0
	uint32_t nNameLength;		// Without the 0
	uint16_t nFields;
	uint16_t nIndex;			// Which table this is, counting from 0
	uint32_t nFieldsOffset;		// To nFields of FDiscGameDataField
};

// Values of FDiscGameDataField::nType.
enum FDiscGameDataType {
	FDISC_GAMEDATA_TEXT,
	FDISC_GAMEDATA_NUMBER,
	FDISC_GAMEDATA_WIDE_TEXT,	// 2 bytes a character

	FDISC_GAMEDATA_TYPE_COUNT
};

struct FDiscGameDataField {
	uint32_t nType;
	union {
		float fNumber;
		uint32_t nTextOffset;	// Ends with a 0. Wide text can start at an odd address
	};
	uint32_t nTextLength;		// In characters, without the 0
};

static_assert( sizeof( FDiscGameData ) == 16, "wrong disc layout" );
static_assert( offsetof( FDiscGameDataTable, nFields ) == 8, "wrong disc layout" );
static_assert( offsetof( FDiscGameDataTable, nFieldsOffset ) == 12, "wrong disc layout" );
static_assert( sizeof( FDiscGameDataTable ) == 16, "wrong disc layout" );
static_assert( offsetof( FDiscGameDataField, nTextOffset ) == 4, "wrong disc layout" );
static_assert( offsetof( FDiscGameDataField, nTextLength ) == 8, "wrong disc layout" );
static_assert( sizeof( FDiscGameDataField ) == 12, "wrong disc layout" );


// Checks that every table, name, field and text is all there, that text ends where its
// length says, and that there are no unknown types. The rest of this file relies on it.
extern bool fdisc_CheckGameData( const FDiscView &File );

// The data a table is part of.
inline const FDiscGameData *fdisc_GetGameData( const FDiscGameDataTable *pTable ) {
	return (const FDiscGameData *)( pTable - pTable->nIndex ) - 1;
}

inline const FDiscGameDataTable *fdisc_GetGameDataTables( const FDiscGameData *pData ) {
	return (const FDiscGameDataTable *)( (const uint8_t *)pData + pData->nTablesOffset );
}

inline const char *fdisc_GetGameDataName( const FDiscGameDataTable *pTable ) {
	return (const char *)fdisc_GetGameData( pTable ) + pTable->nNameOffset;
}

inline const FDiscGameDataField *fdisc_GetGameDataFields( const FDiscGameDataTable *pTable ) {
	return (const FDiscGameDataField *)( (const uint8_t *)fdisc_GetGameData( pTable ) + pTable->nFieldsOffset );
}

// The text of one of pTable's fields, which must not be a number. Wide text is 2 bytes
// a character.
inline const void *fdisc_GetGameDataText( const FDiscGameDataTable *pTable, const FDiscGameDataField *pField ) {
	return (const uint8_t *)fdisc_GetGameData( pTable ) + pField->nTextOffset;
}

#endif
