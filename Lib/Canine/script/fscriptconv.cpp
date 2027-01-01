//////////////////////////////////////////////////////////////////////////////////////
// fscriptconv.cpp - Canine conversion of the disc's compiled scripts to ones for Pawn 4.2.
//
// What changed between the two versions, as far as the game's scripts go:
//	- Instructions have other numbers, and a few have no match.
//	- Jumps hold the distance to the target instead of its address.
//	- Line numbers were instructions. Now they are in a table after the script.
//	- A function that the game called used to end the script by returning to address 0. Now
//	  that runs the instruction there, which has to be a HALT.
//	- Names of functions are in a table of their own, and nothing is packed.
//
// Code gets longer or shorter in places, so each instruction gets a new address. The data
// stays the same, and so do addresses in it.
//////////////////////////////////////////////////////////////////////////////////////

#include "fscriptconv.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <new>
#include <span>
#include <utility>

#include "fdisc_script.h"


namespace {

#pragma pack( push, 1 )

// Offsets are from the start of the file. A table ends where the next one starts.
struct PawnHeader {
	uint32_t nBytes;					// Without the debug table
	uint16_t nMagic;
	uint8_t nFileVersion;
	uint8_t nMinVmVersion;
	uint16_t nFlags;
	uint16_t nFunctionBytes;
	uint32_t nCodeOffset;
	uint32_t nDataOffset;
	uint32_t nHeapOffset;
	uint32_t nStackTopOffset;
	int32_t nMainAddress;
	uint32_t nPublicsOffset;
	uint32_t nNativesOffset;
	uint32_t nLibrariesOffset;
	uint32_t nPublicVariablesOffset;
	uint32_t nTagsOffset;
	uint32_t nNamesOffset;				// A uint16_t with the longest name allowed, then the names
	uint32_t nOverlaysOffset;			// The same as nNamesOffset if there are none
};

struct PawnFunction {
	uint32_t nAddress;
	uint32_t nNameOffset;
};

struct PawnDebugHeader {
	uint32_t nBytes;
	uint16_t nMagic;
	uint8_t nFileVersion;
	uint8_t nMinVmVersion;
	uint16_t nFlags;
	uint16_t nFiles;
	uint16_t nLines;
	uint16_t nSymbols;
	uint16_t nTags;
	uint16_t nAutomatons;
	uint16_t nStates;
};

struct PawnDebugLine {
	uint32_t nAddress;
	uint32_t nLine;
};

#pragma pack( pop )

static_assert( sizeof( PawnHeader ) == 60 );
static_assert( sizeof( PawnFunction ) == 8 );
static_assert( sizeof( PawnDebugHeader ) == 22 );
static_assert( sizeof( PawnDebugLine ) == 8 );

constexpr uint16_t _PAWN_MAGIC = 0xf1e0;			// For 32-bit cells
constexpr uint16_t _PAWN_DEBUG_MAGIC = 0xf1ef;
constexpr uint8_t _PAWN_VERSION = 11;
constexpr uint16_t _PAWN_FLAG_DEBUG_TABLE = 0x02;
constexpr uint16_t _PAWN_MAX_NAME = 31;
constexpr size_t _PAWN_MAX_LINES = 0x7fff;		// Pawn reads the count as signed

constexpr uint32_t _CELL_BYTES = 4;
constexpr uint32_t _NO_ADDRESS = ~0u;


// Instructions that the conversion has to know about.
enum {
	_OLD_MOVE_ALT = 34,
	_OLD_LINE = 125,
	_OLD_SWITCH = 129,
	_OLD_CASE_TABLE = 130,

	_PAWN_PUSH_PRI = 22,
	_PAWN_POP_ALT = 26,
	_PAWN_HALT = 67,
	_PAWN_CASE_TABLE = 74
};

enum class Kind : uint8_t {
	Simple,								// No operand
	Operand,							// One, which stays the same
	Jump,								// One, the address of other code
	Native,								// One, the number of a native
	Line,								// A line number and a file number. Goes to the debug table
	MoveAlt,							// Copies register PRI to ALT. Becomes a push and a pop
	CaseTable							// The number of cases, where to go if none match, then a value
										// and where to go for each case
};

struct Instruction {
	uint8_t nOld;
	uint8_t nPawn;
	Kind eKind;
};

// The instructions in the game's scripts. The old version has more, but nothing to test
// those with.
constexpr Instruction _aInstructions[] = {
	{ 1, 1, Kind::Operand },			// LOAD.pri
	{ 2, 2, Kind::Operand },			// LOAD.alt
	{ 3, 3, Kind::Operand },			// LOAD.S.pri
	{ 4, 4, Kind::Operand },			// LOAD.S.alt
	{ 9, 7, Kind::Simple },				// LOAD.I
	{ 11, 9, Kind::Operand },			// CONST.pri
	{ 12, 10, Kind::Operand },			// CONST.alt
	{ 15, 13, Kind::Operand },			// STOR.pri, now STOR
	{ 17, 14, Kind::Operand },			// STOR.S.pri, now STOR.S
	{ 23, 16, Kind::Simple },			// STOR.I
	{ 25, 81, Kind::Simple },			// LIDX
	{ 27, 83, Kind::Simple },			// IDXADDR
	{ _OLD_MOVE_ALT, 0, Kind::MoveAlt },
	{ 35, 21, Kind::Simple },			// XCHG
	{ 36, _PAWN_PUSH_PRI, Kind::Simple },
	{ 39, 85, Kind::Operand },			// PUSH.C
	{ 40, 86, Kind::Operand },			// PUSH
	{ 41, 87, Kind::Operand },			// PUSH.S
	{ 42, 25, Kind::Simple },			// POP.pri
	{ 43, _PAWN_POP_ALT, Kind::Simple },

	// This used to leave the old top of the stack in ALT and now leaves the new one. None of
	// the game's scripts use that value.
	{ 44, 28, Kind::Operand },			// STACK

	{ 46, 30, Kind::Simple },			// PROC
	{ 48, 32, Kind::Simple },			// RETN
	{ 49, 33, Kind::Jump },				// CALL
	{ 51, 34, Kind::Jump },				// JUMP
	{ 53, 35, Kind::Jump },				// JZER
	{ 54, 36, Kind::Jump },				// JNZ
	{ 55, 92, Kind::Jump },				// JEQ
	{ 56, 93, Kind::Jump },				// JNEQ
	{ 61, 94, Kind::Jump },				// JSLESS
	{ 62, 95, Kind::Jump },				// JSLEQ
	{ 63, 96, Kind::Jump },				// JSGRTR
	{ 64, 97, Kind::Jump },				// JSGEQ
	{ 72, 42, Kind::Simple },			// SMUL
	{ 74, 43, Kind::Simple },			// SDIV.alt, now SDIV
	{ 78, 44, Kind::Simple },			// ADD
	{ 84, 49, Kind::Simple },			// NOT
	{ 87, 100, Kind::Operand },			// ADD.C
	{ 88, 101, Kind::Operand },			// SMUL.C
	{ 89, 102, Kind::Simple },			// ZERO.pri
	{ 90, 103, Kind::Simple },			// ZERO.alt
	{ 91, 104, Kind::Operand },			// ZERO
	{ 92, 105, Kind::Operand },			// ZERO.S
	{ 101, 54, Kind::Simple },			// SLESS
	{ 105, 106, Kind::Operand },		// EQ.C.pri
	{ 109, 108, Kind::Operand },		// INC
	{ 110, 109, Kind::Operand },		// INC.S
	{ 111, 60, Kind::Simple },			// INC.I
	{ 114, 110, Kind::Operand },		// DEC
	{ 121, 68, Kind::Operand },			// BOUNDS
	{ 123, 69, Kind::Native },			// SYSREQ.C, now SYSREQ
	{ _OLD_LINE, 0, Kind::Line },
	{ _OLD_SWITCH, 70, Kind::Jump },	// The target is a case table
	{ _OLD_CASE_TABLE, _PAWN_CASE_TABLE, Kind::CaseTable },
	{ 131, 71, Kind::Simple },			// SWAP.pri
};

}


// Finds the instruction at a cell, and how many cells it takes before and after. Returns
// NULL if it isn't one of the above, or if it runs past the end of the code.
static const Instruction *_FindInstruction( std::span<const uint32_t> Code, size_t nCell, size_t *pnOldCells, size_t *pnNewCells ) {
	const Instruction *pFound = nullptr;
	for( const Instruction &Candidate : _aInstructions ) {
		if( Candidate.nOld == Code[nCell] ) {
			pFound = &Candidate;
			break;
		}
	}
	if( !pFound ) {
		return nullptr;
	}

	const size_t nCellsLeft = Code.size() - nCell;
	switch( pFound->eKind ) {
		case Kind::Simple:
			*pnOldCells = *pnNewCells = 1;
			break;
		case Kind::Operand:
		case Kind::Jump:
		case Kind::Native:
			*pnOldCells = *pnNewCells = 2;
			break;
		case Kind::Line:
			*pnOldCells = 3;
			*pnNewCells = 0;
			break;
		case Kind::MoveAlt:
			*pnOldCells = 1;
			*pnNewCells = 2;
			break;
		case Kind::CaseTable:
			if( nCellsLeft < 3 || Code[nCell + 1] > (nCellsLeft - 3) / 2 ) {
				return nullptr;
			}
			*pnOldCells = *pnNewCells = 3 + 2 * (size_t)Code[nCell + 1];
			break;
	}

	return *pnOldCells <= nCellsLeft ? pFound : nullptr;
}


const char *fscriptconv_Convert( const FDiscView &File, FConvertedScript *pConverted ) {
	FDiscScript Script;
	if( !fdisc_ReadScript( File, &Script ) ) {
		return "not a script from the disc, or damaged";
	}

	const size_t nCells = Script.nCodeCells + Script.nDataCells;
	const std::unique_ptr<uint32_t[]> pnCells( new( std::nothrow ) uint32_t[nCells + 1] );
	const std::unique_ptr<uint32_t[]> pnNewAddresses( new( std::nothrow ) uint32_t[Script.nCodeCells + 1] );
	if( !pnCells || !pnNewAddresses ) {
		return "out of memory";
	}
	if( !fdisc_UnpackScript( Script, pnCells.get() ) ) {
		return "the packed code is damaged";
	}

	const std::span<const uint32_t> Code( pnCells.get(), Script.nCodeCells );
	const std::span<const uint32_t> Data( pnCells.get() + Script.nCodeCells, Script.nDataCells );
	const std::span<const FDiscScriptFunction> Publics( Script.pPublics, Script.pHeader->nPublics );
	const std::span<const FDiscScriptFunction> Natives( Script.pNatives, Script.pHeader->nNatives );

	// The new address of each instruction, counted in cells for now. It starts after the HALT.
	// A line number goes away, so jumps to one go to what follows it.
	size_t nNewCodeCells = 2;
	size_t nLines = 0;
	std::fill_n( pnNewAddresses.get(), Script.nCodeCells, _NO_ADDRESS );
	for( size_t nCell = 0, nOldCells, nNewCells; nCell < Code.size(); nCell += nOldCells ) {
		const Instruction *pInstruction = _FindInstruction( Code, nCell, &nOldCells, &nNewCells );
		if( !pInstruction ) {
			return "unknown instruction";
		}
		pnNewAddresses[nCell] = (uint32_t)nNewCodeCells;
		nNewCodeCells += nNewCells;
		nLines += pInstruction->eKind == Kind::Line;
	}
	if( nLines > _PAWN_MAX_LINES ) {
		return "too many lines";
	}

	const auto FindNewAddress = [&]( uint32_t nOldAddress ) {
		const size_t nCell = nOldAddress / _CELL_BYTES;
		if( nOldAddress % _CELL_BYTES || nCell >= Code.size() || pnNewAddresses[nCell] == _NO_ADDRESS ) {
			return _NO_ADDRESS;
		}
		return pnNewAddresses[nCell] * _CELL_BYTES;
	};

	// Lay out the file.
	size_t nNamesBytes = sizeof( uint16_t );
	for( const auto &Functions : { Publics, Natives } ) {
		for( const FDiscScriptFunction &Function : Functions ) {
			nNamesBytes += std::strlen( Function.szName ) + 1;
		}
	}

	const size_t nPublicsOffset = sizeof( PawnHeader );
	const size_t nNativesOffset = nPublicsOffset + Publics.size() * sizeof( PawnFunction );
	const size_t nNamesOffset = nNativesOffset + Natives.size() * sizeof( PawnFunction );
	const size_t nCodeOffset = (nNamesOffset + nNamesBytes + _CELL_BYTES - 1) / _CELL_BYTES * _CELL_BYTES;
	const size_t nDataOffset = nCodeOffset + nNewCodeCells * _CELL_BYTES;
	const size_t nHeapOffset = nDataOffset + Data.size() * _CELL_BYTES;
	const size_t nDebugBytes = sizeof( PawnDebugHeader ) + nLines * sizeof( PawnDebugLine );

	constexpr size_t nMaxOffset = std::numeric_limits<int32_t>::max();
	if( nHeapOffset > nMaxOffset || Script.nStackBytes > nMaxOffset - nHeapOffset ) {
		return "too large";
	}

	std::unique_ptr<uint8_t[]> pFile( new( std::nothrow ) uint8_t[nHeapOffset + nDebugBytes]() );
	if( !pFile ) {
		return "out of memory";
	}

	PawnHeader Header = {};
	Header.nBytes = (uint32_t)nHeapOffset;
	Header.nMagic = _PAWN_MAGIC;
	Header.nFileVersion = _PAWN_VERSION;
	Header.nMinVmVersion = _PAWN_VERSION;
	Header.nFlags = _PAWN_FLAG_DEBUG_TABLE;
	Header.nFunctionBytes = sizeof( PawnFunction );
	Header.nCodeOffset = (uint32_t)nCodeOffset;
	Header.nDataOffset = (uint32_t)nDataOffset;
	Header.nHeapOffset = (uint32_t)nHeapOffset;
	Header.nStackTopOffset = (uint32_t)(nHeapOffset + Script.nStackBytes);
	Header.nMainAddress = -1;
	Header.nPublicsOffset = (uint32_t)nPublicsOffset;
	Header.nNativesOffset = (uint32_t)nNativesOffset;
	Header.nLibrariesOffset = (uint32_t)nNamesOffset;
	Header.nPublicVariablesOffset = (uint32_t)nNamesOffset;
	Header.nTagsOffset = (uint32_t)nNamesOffset;
	Header.nNamesOffset = (uint32_t)nNamesOffset;
	Header.nOverlaysOffset = (uint32_t)nNamesOffset;
	std::memcpy( pFile.get(), &Header, sizeof( Header ) );

	// The functions, and their names. Pawn looks publics up with a binary search.
	size_t nNameOffset = nNamesOffset + sizeof( uint16_t );
	std::memcpy( &pFile[nNamesOffset], &_PAWN_MAX_NAME, sizeof( uint16_t ) );

	const auto WriteFunction = [&]( size_t nOffset, const FDiscScriptFunction &Function, uint32_t nAddress ) {
		const size_t nNameBytes = std::strlen( Function.szName ) + 1;
		const PawnFunction NewFunction = { nAddress, (uint32_t)nNameOffset };
		std::memcpy( &pFile[nOffset], &NewFunction, sizeof( NewFunction ) );
		std::memcpy( &pFile[nNameOffset], Function.szName, nNameBytes );
		nNameOffset += nNameBytes;
	};

	for( size_t i = 0; i < Publics.size(); ++i ) {
		const uint32_t nAddress = FindNewAddress( Publics[i].nAddress );
		if( nAddress == _NO_ADDRESS ) {
			return "a function starts outside the code";
		}
		if( i > 0 && std::strcmp( Publics[i - 1].szName, Publics[i].szName ) >= 0 ) {
			return "the functions aren't in order of name";
		}
		WriteFunction( nPublicsOffset + i * sizeof( PawnFunction ), Publics[i], nAddress );
	}
	for( size_t i = 0; i < Natives.size(); ++i ) {
		WriteFunction( nNativesOffset + i * sizeof( PawnFunction ), Natives[i], 0 );
	}

	// The code, and the line numbers on the side.
	PawnDebugHeader DebugHeader = {};
	DebugHeader.nBytes = (uint32_t)nDebugBytes;
	DebugHeader.nMagic = _PAWN_DEBUG_MAGIC;
	DebugHeader.nFileVersion = _PAWN_VERSION;
	DebugHeader.nMinVmVersion = _PAWN_VERSION;
	DebugHeader.nLines = (uint16_t)nLines;
	std::memcpy( &pFile[nHeapOffset], &DebugHeader, sizeof( DebugHeader ) );

	size_t nLineOffset = nHeapOffset + sizeof( PawnDebugHeader );
	uint32_t nAddress = 0;

	const auto WriteCell = [&]( uint32_t nValue ) {
		std::memcpy( &pFile[nCodeOffset + nAddress], &nValue, _CELL_BYTES );
		nAddress += _CELL_BYTES;
	};

	// The distance counts from the cell before the one that holds it.
	const auto WriteJump = [&]( uint32_t nOldTarget ) {
		const uint32_t nTarget = FindNewAddress( nOldTarget );
		if( nTarget == _NO_ADDRESS ) {
			return false;
		}
		WriteCell( nTarget - (nAddress - _CELL_BYTES) );
		return true;
	};

	WriteCell( _PAWN_HALT );
	WriteCell( 0 );

	for( size_t nCell = 0, nOldCells, nNewCells; nCell < Code.size(); nCell += nOldCells ) {
		const Instruction &Current = *_FindInstruction( Code, nCell, &nOldCells, &nNewCells );
		switch( Current.eKind ) {
			case Kind::Simple:
				WriteCell( Current.nPawn );
				break;

			case Kind::Operand:
				WriteCell( Current.nPawn );
				WriteCell( Code[nCell + 1] );
				break;

			case Kind::Native:
				if( Code[nCell + 1] >= Natives.size() ) {
					return "calls a native that isn't in its list";
				}
				WriteCell( Current.nPawn );
				WriteCell( Code[nCell + 1] );
				break;

			case Kind::Jump:
				WriteCell( Current.nPawn );
				if( !WriteJump( Code[nCell + 1] ) ) {
					return "jumps to something that isn't an instruction";
				}
				if( Current.nOld == _OLD_SWITCH && Code[Code[nCell + 1] / _CELL_BYTES] != _OLD_CASE_TABLE ) {
					return "a switch has no case table";
				}
				break;

			case Kind::Line: {
				const PawnDebugLine Line = { nAddress, Code[nCell + 1] };
				std::memcpy( &pFile[nLineOffset], &Line, sizeof( Line ) );
				nLineOffset += sizeof( Line );
				break;
			}

			case Kind::MoveAlt:
				WriteCell( _PAWN_PUSH_PRI );
				WriteCell( _PAWN_POP_ALT );
				break;

			case Kind::CaseTable: {
				const size_t nCases = Code[nCell + 1];
				WriteCell( Current.nPawn );
				WriteCell( (uint32_t)nCases );
				for( size_t i = 0; i <= nCases; ++i ) {
					const size_t nCase = nCell + 2 + 2 * i;
					if( !WriteJump( Code[nCase] ) ) {
						return "a case jumps to something that isn't an instruction";
					}
					if( i < nCases ) {
						WriteCell( Code[nCase + 1] );
					}
				}
				break;
			}
		}
	}

	if( !Data.empty() ) {
		std::memcpy( &pFile[nDataOffset], Data.data(), Data.size_bytes() );
	}

	*pConverted = { std::move( pFile ), nHeapOffset + nDebugBytes };
	return nullptr;
}
