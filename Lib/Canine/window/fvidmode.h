//////////////////////////////////////////////////////////////////////////////////////
// fvidmode.h - Canine's list of monitors and display modes.
//
// fvidmode_win.cpp also defines the functions of fvid.h that give this list to the game:
// fvid_Enumerate, fvid_EnumerateReset, fvid_HasEnumerated, fvid_GetDeviceCount,
// fvid_GetDeviceInfo, fvid_GetModeCount and fvid_GetModeInfo.
//
// The list comes from Windows and not from a graphics API, so it is the same for every
// renderer, and settings saved with one renderer work with the other.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FVIDMODE_H_
#define _FVIDMODE_H_ 1

#include "fang.h"
#include "fvid.h"


typedef struct {
	FVidDev_t Dev;
	FVidMode_t Mode;
	void *hMonitor;			// On Windows, an HMONITOR
} FVidModeChoice_t;

// Finds the monitor and the mode that the game asks for. If one of them isn't there, like a
// monitor that was unplugged, this takes the first in the list. FALSE if there is no monitor.
extern BOOL fvidmode_Choose( const FVidWin_t *pWinInfo, FVidModeChoice_t *pChoice );

#endif
