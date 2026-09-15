//////////////////////////////////////////////////////////////////////////////////////
// pctext.cpp - PC port: Xbox wording in the retail text tables, said for a PC.
// See pctext.h.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "fclib.h"
#include "pctext.h"

typedef struct {
	cwchar *pwszXbox;
	cwchar *pwszPC;
} _Replacement_t;

static const _Replacement_t _aReplacements[] = {
	// saving a profile to the hard disk: "Do not power off your" / "Xbox console."
	{ L"Xbox console.",						L"PC." },
	// not enough room to save
	{ L"Your Xbox doesn't have enough",		L"Your PC doesn't have enough" },
	// buttons that leave for the dashboard - on PC the game quits (gameloop_ScheduleExit)
	{ L"Launch Xbox Dashboard",				L"Quit Game" },
	{ L"Xbox Dashboard",					L"Quit Game" },
	{ L"Xbox Hard Disk",					L"Hard Disk" },
	{ L"hard disk",							L"Hard Disk" },
	// the select profile screen names where profiles are kept
	{ L"Memory Unit:",						L"Location:" },
	// saving during a level (the two %c are line breaks)
	{ L"Accessing memory unit.%cDo not touch the memory unit%cor the power button.",
											L"Saving your progress.%cDo not turn off%cyour PC." },
};

cwchar *pctext_ForPC( cwchar *pwszText ) {
#if FANG_PLATFORM_WIN
	if( pwszText ) {
		for( u32 i = 0; i < sizeof( _aReplacements ) / sizeof( _aReplacements[0] ); ++i ) {
			if( !fclib_wcscmp( pwszText, _aReplacements[i].pwszXbox ) ) {
				return _aReplacements[i].pwszPC;
			}
		}
	}
#endif
	return pwszText;
}
