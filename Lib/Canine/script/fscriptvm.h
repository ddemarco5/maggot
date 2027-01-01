//////////////////////////////////////////////////////////////////////////////////////
// fscriptvm.h - Canine script running, on Pawn 4.2.
//
// What the engine needs around Pawn's own functions: loading a converted script, calling its
// functions, and finding out where it is when something goes wrong.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FSCRIPTVM_H_
#define _FSCRIPTVM_H_ 1

#include "fang.h"
#include "amx.h"


struct tagAMX_DBG_LINE;

struct FScriptProgram {
	AMX Amx;								// Ready to run. Each instance of the script starts as a copy of this
	void *pData;							// The script's variables. All instances use the same memory, so they take turns
	u32 nDataBytes;
	const struct tagAMX_DBG_LINE *paLines;	// Line numbers, in the order of the code
	u32 nLines;
	char szName[32];

	// So that a problem in every frame doesn't fill the log
	u32 nReports;
	int nReportedError;
	s32 nReportedLine;
};


// Loads a script by the name that the game's data has for it, such as "wemmine01.sma". The
// memory comes from fres. Returns NULL if it can't be used, and says why in the log.
extern FScriptProgram *fscriptvm_Load( cchar *pszScriptName, const AMX_NATIVE_INFO *paNatives, u32 nNatives );

// Calls a function of the script, by the index from amx_FindPublic(). Returns FALSE if it
// didn't run to its end, and says why in the log.
extern BOOL fscriptvm_Call( AMX *pAMX, int nFunction, const cell *paArgs, u32 nArgs );

// Natives get arrays and strings as an address in the script's data. Returns NULL if it is
// outside of that.
extern cell *fscriptvm_GetAddress( AMX *pAMX, cell nAddress );

// The line that the script is at while it calls a native. In between, the line of the last call.
extern s32 fscriptvm_GetLine( AMX *pAMX );

#endif
