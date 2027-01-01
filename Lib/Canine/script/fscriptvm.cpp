//////////////////////////////////////////////////////////////////////////////////////
// fscriptvm.cpp - Canine script running, on Pawn 4.2.
//
// TODO: Load the scripts from the cache, once the game converts them itself. See "Later:
// convert at first run" in docs/PORT_PLAN.md.
//////////////////////////////////////////////////////////////////////////////////////

#include "fscriptvm.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "amxdbg.h"
#include "fres.h"


namespace {

constexpr u32 _MAX_FILE_BYTES = 1024 * 1024;			// Retail's largest is well under 100 KB
constexpr u32 _MAX_PROGRAM_BYTES = 4 * 1024 * 1024;		// With its heap and stack
constexpr u32 _ALIGNMENT = 16;
constexpr u32 _MAX_REPORTS = 20;						// Per script
constexpr long _PROGRAM_TAG = AMX_USERTAG( 'p', 'r', 'o', 'g' );

constexpr u32 _Align( u32 nBytes ) {
	return (nBytes + _ALIGNMENT - 1) & ~(_ALIGNMENT - 1);
}


// Converted scripts are in data\scripts beside the exe, and have the name of the original
// with another extension.
FILE *_Open( cchar *pszScriptName ) {
	WCHAR wszPath[MAX_PATH + 64];
	const DWORD nChars = GetModuleFileNameW( NULL, wszPath, MAX_PATH );
	if( !nChars || nChars >= MAX_PATH ) {
		return NULL;
	}
	DWORD nFolderChars = nChars;
	while( nFolderChars && wszPath[nFolderChars - 1] != L'\\' ) {
		--nFolderChars;
	}

	cchar *pszExtension = strrchr( pszScriptName, '.' );
	const int nNameChars = (int)(pszExtension ? pszExtension - pszScriptName : strlen( pszScriptName ));
	if( nNameChars > 31 ) {
		return NULL;
	}
	swprintf_s( wszPath + nFolderChars, MAX_PATH + 64 - nFolderChars, L"data\\scripts\\%.*hs.amx", nNameChars, pszScriptName );
	return _wfopen( wszPath, L"rb" );
}


bool _IsHeaderValid( const AMX_HEADER &Header, u32 nFileBytes ) {
	return Header.magic == AMX_MAGIC &&
		   Header.cod >= (s32)sizeof( AMX_HEADER ) &&
		   Header.dat >= Header.cod &&
		   Header.hea >= Header.dat &&
		   Header.size == Header.hea &&
		   Header.stp > Header.hea && (u32)Header.stp <= _MAX_PROGRAM_BYTES &&
		   (u32)Header.size <= nFileBytes &&
		   Header.defsize == sizeof( AMX_FUNCSTUB ) &&
		   Header.publics >= (s32)sizeof( AMX_HEADER ) &&
		   Header.natives >= Header.publics &&
		   Header.libraries >= Header.natives &&
		   Header.nametable >= Header.libraries &&
		   Header.nametable <= Header.cod - (s32)sizeof( u16 );
}


// Pawn looks up names and starts functions without checking where they are.
bool _AreFunctionsValid( const u8 *pProgram ) {
	const AMX_HEADER *pHeader = (const AMX_HEADER *)pProgram;
	const s32 nPublics = (pHeader->natives - pHeader->publics) / (s32)sizeof( AMX_FUNCSTUB );
	const s32 nNatives = (pHeader->libraries - pHeader->natives) / (s32)sizeof( AMX_FUNCSTUB );
	const AMX_FUNCSTUB *paPublics = (const AMX_FUNCSTUB *)(pProgram + pHeader->publics);
	const AMX_FUNCSTUB *paNatives = (const AMX_FUNCSTUB *)(pProgram + pHeader->natives);

	const auto IsNameValid = [&]( const AMX_FUNCSTUB &Function ) {
		return Function.nameofs >= (u32)pHeader->nametable && Function.nameofs < (u32)pHeader->cod &&
			   memchr( pProgram + Function.nameofs, 0, (u32)pHeader->cod - Function.nameofs );
	};
	const auto IsPublicValid = [&]( const AMX_FUNCSTUB &Function ) {
		return IsNameValid( Function ) && Function.address < (u32)(pHeader->dat - pHeader->cod) && Function.address % sizeof( cell ) == 0;
	};
	const auto IsNativeValid = [&]( const AMX_FUNCSTUB &Function ) {
		return IsNameValid( Function ) && Function.address == 0;
	};
	return std::all_of( paPublics, paPublics + nPublics, IsPublicValid ) && std::all_of( paNatives, paNatives + nNatives, IsNativeValid );
}


// A script without line numbers still runs.
void _FindLines( FScriptProgram *pProgram, const u8 *pDebug, u32 nDebugBytes ) {
	const AMX_DBG_HDR *pHeader = (const AMX_DBG_HDR *)pDebug;
	if( nDebugBytes < sizeof( AMX_DBG_HDR ) || pHeader->magic != AMX_DBG_MAGIC || pHeader->files != 0 || pHeader->lines < 0 ||
		(nDebugBytes - sizeof( AMX_DBG_HDR )) / sizeof( AMX_DBG_LINE ) < (size_t)pHeader->lines ) {
		DEVPRINTF( "fscriptvm_Load(): '%s' has no line numbers.\n", pProgram->szName );
		return;
	}
	pProgram->paLines = (const AMX_DBG_LINE *)(pHeader + 1);
	pProgram->nLines = (u32)pHeader->lines;
}


FScriptProgram *_GetProgram( AMX *pAMX ) {
	void *pProgram = NULL;
	amx_GetUserData( pAMX, _PROGRAM_TAG, &pProgram );
	return (FScriptProgram *)pProgram;
}


bool _ShouldReport( FScriptProgram *pProgram, int nError, s32 nLine ) {
	if( pProgram->nReports >= _MAX_REPORTS || (pProgram->nReportedError == nError && pProgram->nReportedLine == nLine) ) {
		return false;
	}
	++pProgram->nReports;
	pProgram->nReportedError = nError;
	pProgram->nReportedLine = nLine;
	return true;
}


cchar *_GetErrorText( int nError ) {
	switch( nError ) {
		case AMX_ERR_STACKERR:	return "its stack is full";
		case AMX_ERR_BOUNDS:	return "it used an index outside of an array";
		case AMX_ERR_MEMACCESS:	return "it used an address outside of its data";
		case AMX_ERR_NATIVE:	return "a native failed";
		case AMX_ERR_DIVIDE:	return "it divided by zero";
		case AMX_ERR_INDEX:		return "it doesn't have that function";
		default:				return "see AMX_ERR in Pawn's amx.h";
	}
}


// Stands in for natives that nothing registers. Pawn doesn't start a script at all if one is
// missing, even if the script never calls it.
cell AMX_NATIVE_CALL _MissingNative( AMX *pAMX, const cell *paParams ) {
	const s32 nLine = fscriptvm_GetLine( pAMX );
	FScriptProgram *pProgram = _GetProgram( pAMX );
	if( _ShouldReport( pProgram, AMX_ERR_NOTFOUND, nLine ) ) {
		DEVPRINTF( "fscriptvm: '%s' calls a native in line %d that nothing registers - ignored.\n", pProgram->szName, nLine );
	}
	return 0;
}


void _RegisterNatives( FScriptProgram *pProgram, const AMX_NATIVE_INFO *paNatives, u32 nNatives ) {
	AMX *pAMX = &pProgram->Amx;
	if( amx_Register( pAMX, paNatives, (int)nNatives ) == AMX_ERR_NONE ) {
		return;
	}

	const AMX_HEADER *pHeader = (const AMX_HEADER *)pAMX->base;
	const AMX_FUNCSTUB *paFunctions = (const AMX_FUNCSTUB *)(pAMX->base + pHeader->natives);
	int nFunctions = 0;
	amx_NumNatives( pAMX, &nFunctions );
	for( int i = 0; i < nFunctions; ++i ) {
		if( paFunctions[i].address ) {
			continue;
		}
		cchar *pszName = (cchar *)pAMX->base + paFunctions[i].nameofs;
		DEVPRINTF( "fscriptvm_Load(): '%s' uses native '%s', which nothing registers.\n", pProgram->szName, pszName );
		const AMX_NATIVE_INFO Missing = { pszName, _MissingNative };
		amx_Register( pAMX, &Missing, 1 );
	}
}


FScriptProgram *_Load( FILE *pFile, cchar *pszScriptName ) {
	AMX_HEADER Header;
	fseek( pFile, 0, SEEK_END );
	const long nSeekBytes = ftell( pFile );
	fseek( pFile, 0, SEEK_SET );
	if( nSeekBytes < (long)sizeof( Header ) || nSeekBytes > (long)_MAX_FILE_BYTES || fread( &Header, sizeof( Header ), 1, pFile ) != 1 ||
		!_IsHeaderValid( Header, (u32)nSeekBytes ) ) {
		DEVPRINTF( "fscriptvm_Load(): The converted '%s' is damaged. Build the 'scripts' target again.\n", pszScriptName );
		return NULL;
	}

	// One block with all of it: the struct, the program with its heap and stack, and the line numbers
	const u32 nDebugBytes = (u32)nSeekBytes - (u32)Header.size;
	const u32 nProgramOffset = _Align( sizeof( FScriptProgram ) );
	const u32 nDebugOffset = nProgramOffset + _Align( (u32)Header.stp );
	u8 *pBlock = (u8 *)fres_AlignedAllocAndZero( nDebugOffset + nDebugBytes, _ALIGNMENT );
	if( !pBlock ) {
		DEVPRINTF( "fscriptvm_Load(): Not enough memory for '%s'.\n", pszScriptName );
		return NULL;
	}

	fseek( pFile, 0, SEEK_SET );
	if( fread( pBlock + nProgramOffset, 1, (size_t)Header.size, pFile ) != (size_t)Header.size ||
		fread( pBlock + nDebugOffset, 1, nDebugBytes, pFile ) != nDebugBytes ) {
		DEVPRINTF( "fscriptvm_Load(): Could not read all of the converted '%s'.\n", pszScriptName );
		return NULL;
	}
	if( !_AreFunctionsValid( pBlock + nProgramOffset ) ) {
		DEVPRINTF( "fscriptvm_Load(): The converted '%s' is damaged. Build the 'scripts' target again.\n", pszScriptName );
		return NULL;
	}

	FScriptProgram *pProgram = (FScriptProgram *)pBlock;
	strncpy_s( pProgram->szName, pszScriptName, _TRUNCATE );
	pProgram->pData = pBlock + nProgramOffset + Header.dat;
	pProgram->nDataBytes = (u32)(Header.hea - Header.dat);
	_FindLines( pProgram, pBlock + nDebugOffset, nDebugBytes );

	const int nError = amx_Init( &pProgram->Amx, pBlock + nProgramOffset );
	if( nError != AMX_ERR_NONE ) {
		DEVPRINTF( "fscriptvm_Load(): Pawn refuses the converted '%s' (error %d). Build the 'scripts' target again.\n",
				   pszScriptName, nError );
		return NULL;
	}
	amx_SetUserData( &pProgram->Amx, _PROGRAM_TAG, pProgram );
	return pProgram;
}

} // namespace


FScriptProgram *fscriptvm_Load( cchar *pszScriptName, const AMX_NATIVE_INFO *paNatives, u32 nNatives ) {
	FILE *pFile = _Open( pszScriptName );
	if( !pFile ) {
		DEVPRINTF( "fscriptvm_Load(): There is no converted '%s' in data\\scripts beside the game. "
				   "The 'scripts' target of the build makes them (docs/BUILD.md).\n", pszScriptName );
		return NULL;
	}

	const FResFrame_t Frame = fres_GetFrame();
	FScriptProgram *pProgram = _Load( pFile, pszScriptName );
	fclose( pFile );
	if( !pProgram ) {
		fres_ReleaseFrame( Frame );
		return NULL;
	}

	_RegisterNatives( pProgram, paNatives, nNatives );
	return pProgram;
}


BOOL fscriptvm_Call( AMX *pAMX, int nFunction, const cell *paArgs, u32 nArgs ) {
	const cell nStack = pAMX->stk;
	const cell nHeap = pAMX->hea;

	// The last argument goes first.
	int nError = AMX_ERR_NONE;
	for( u32 i = nArgs; i > 0 && nError == AMX_ERR_NONE; --i ) {
		nError = amx_Push( pAMX, paArgs[i - 1] );
	}
	if( nError == AMX_ERR_NONE ) {
		cell nResult;
		nError = amx_Exec( pAMX, &nResult, nFunction );
	}
	if( nError == AMX_ERR_NONE ) {
		return TRUE;
	}

	// Pawn doesn't always clean up after an error, and the script will be called again.
	pAMX->stk = nStack;
	pAMX->hea = nHeap;
	pAMX->paramcount = 0;

	// The old VM carried on in one case: it read and wrote outside of the script's data.
	FScriptProgram *pProgram = _GetProgram( pAMX );
	const s32 nLine = fscriptvm_GetLine( pAMX );
	if( _ShouldReport( pProgram, nError, nLine ) ) {
		DEVPRINTF( "fscriptvm: '%s' was stopped after its last native call, in line %d: %s (error %d).\n",
				   pProgram->szName, nLine, _GetErrorText( nError ), nError );
	}
	return FALSE;
}


cell *fscriptvm_GetAddress( AMX *pAMX, cell nAddress ) {
	const bool bInVariables = nAddress >= 0 && nAddress < pAMX->hea;	// Or on the heap, which follows them
	const bool bOnStack = nAddress >= pAMX->stk && nAddress < pAMX->stp;
	if( !bInVariables && !bOnStack ) {
		return NULL;
	}
	return (cell *)((u8 *)_GetProgram( pAMX )->pData + nAddress);
}


s32 fscriptvm_GetLine( AMX *pAMX ) {
	const FScriptProgram *pProgram = _GetProgram( pAMX );
	const AMX_DBG_LINE *pEnd = pProgram->paLines + pProgram->nLines;

	// amx.cip is already behind the instruction that calls the native.
	const AMX_DBG_LINE *pNext = std::lower_bound( pProgram->paLines, pEnd, (u32)pAMX->cip,
												  []( const AMX_DBG_LINE &Line, u32 nAddress ) { return Line.address < nAddress; } );
	return pNext == pProgram->paLines ? 0 : pNext[-1].line;
}
