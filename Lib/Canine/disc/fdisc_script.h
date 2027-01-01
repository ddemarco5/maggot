//////////////////////////////////////////////////////////////////////////////////////
// fdisc_script.h - Canine description of the compiled scripts as they are on the disc.
//
// A script (.sma) was made by the compiler of Small, the language that became Pawn. After
// the header come the tables of functions, then the code, and then the data with the
// script's variables. All of it is in cells of 4 bytes.
//
// Code and data are packed together: a cell takes 1 to 5 bytes, with 7 bits of the value in
// each, the highest ones first. Bit 7 is set in all but the last. The value is signed, so
// bit 6 of the first byte also stands for the bits that were left out above it.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDISC_SCRIPT_H_
#define _FDISC_SCRIPT_H_ 1

#include "fdisc_view.h"


enum {
	FDISC_SCRIPT_MAGIC = 0xf1e0,
	FDISC_SCRIPT_VERSION = 5,

	FDISC_SCRIPT_FLAG_PACKED = 0x04
};

#pragma pack( push, 1 )

// Offsets are from the start of the file as it would be without packing.
struct FDiscScriptHeader {
	uint32_t nBytes;					// As it is on the disc
	uint16_t nMagic;
	uint8_t nFileVersion;
	uint8_t nMinVmVersion;
	uint16_t nFlags;
	uint16_t nFunctionBytes;			// Size of an FDiscScriptFunction
	uint32_t nCodeOffset;
	uint32_t nDataOffset;
	uint32_t nHeapOffset;				// The end of the data
	uint32_t nStackTopOffset;			// The heap and the stack share the space up to here
	int32_t nMainAddress;				// -1 without a main function
	uint16_t nPublics;					// Functions that the game can call
	uint32_t nPublicsOffset;
	uint16_t nNatives;					// Functions of the game that the script calls
	uint32_t nNativesOffset;
	uint16_t nLibraries;
	uint32_t nLibrariesOffset;
	uint16_t nPublicVariables;
	uint32_t nPublicVariablesOffset;
	uint16_t nTags;
	uint32_t nTagsOffset;
	uint16_t nReserved;
};

struct FDiscScriptFunction {
	uint32_t nAddress;					// From the start of the code. 0 for a native
	char szName[20];
};

#pragma pack( pop )

static_assert( offsetof( FDiscScriptHeader, nPublics ) == 32, "wrong disc layout" );
static_assert( sizeof( FDiscScriptHeader ) == 64, "wrong disc layout" );
static_assert( sizeof( FDiscScriptFunction ) == 24, "wrong disc layout" );


struct FDiscScript {
	const FDiscScriptHeader *pHeader;
	const FDiscScriptFunction *pPublics;
	const FDiscScriptFunction *pNatives;
	const uint8_t *pPacked;
	size_t nPackedBytes;
	size_t nCodeCells;
	size_t nDataCells;
	size_t nStackBytes;					// For the heap and the stack together
};

// Finds the parts of a script. Returns false if one of them isn't all there, or if the
// script uses something that no script of the game does. Doesn't look at the code.
extern bool fdisc_ReadScript( const FDiscView &File, FDiscScript *pScript );

// Unpacks the code, and the data after it. pnCells needs room for both. Returns false if
// they aren't exactly as long as the header says.
extern bool fdisc_UnpackScript( const FDiscScript &Script, uint32_t *pnCells );

#endif
