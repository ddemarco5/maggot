//////////////////////////////////////////////////////////////////////////////////////
// fscriptconv.h - Canine conversion of the disc's compiled scripts to ones for Pawn 4.2.
//
// The disc has scripts for the 2002 version of Pawn, and today's can't load those. This
// writes the same script in the format that it does load (file version 11, 32-bit cells).
//
// It only works in memory and doesn't use the rest of the engine. port/scriptconv is a
// program around it that runs during the build.
//
// TODO: Call this from the game instead, the first time it runs, and keep the results in a
// cache. See "Later: convert at first run" in docs/PORT_PLAN.md.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FSCRIPTCONV_H_
#define _FSCRIPTCONV_H_ 1

#include <memory>

#include "fdisc_view.h"


struct FConvertedScript {
	// The script, and after it a debug table with the line number of each statement. The
	// script's own size is in its header, like in every file from Pawn's compiler.
	std::unique_ptr<uint8_t[]> pFile;
	size_t nFileBytes;
};

// Returns NULL if it worked, and otherwise what is wrong with the script.
extern const char *fscriptconv_Convert( const FDiscView &File, FConvertedScript *pConverted );

#endif
