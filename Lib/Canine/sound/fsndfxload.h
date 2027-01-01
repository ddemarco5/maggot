//////////////////////////////////////////////////////////////////////////////////////
// fsndfxload.h - Canine loading of sound effect banks: from the file to the engine's structs.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FSNDFXLOAD_H_
#define _FSNDFXLOAD_H_ 1

#include "fang.h"
#include "fdata.h"
#include "fdisc_view.h"


// Checks the file and builds the bank in one block of resource memory. The handles and the
// key are left for the caller, and are 0 until then.
//
// Returns NULL if the file is damaged or there isn't enough memory.
extern FData_SFxBank_Header_t *fsndfxload_Build( const FDiscView &File, cchar *pszResName );

#endif
