//////////////////////////////////////////////////////////////////////////////////////
// pctext.h - PC port: Xbox wording in the retail text tables, said for a PC.
//
// The retail data only has the Xbox strings ("Do not power off your / Xbox
// console.", "Launch Xbox Dashboard", ...). Text loaders pass every string
// through pctext_ForPC(), which returns a PC replacement for the few that
// name Xbox hardware and the string itself otherwise. English only.
//////////////////////////////////////////////////////////////////////////////////////
#ifndef _PCTEXT_H_
#define _PCTEXT_H_ 1

#include "fang.h"

extern cwchar *pctext_ForPC( cwchar *pwszText );

#endif
