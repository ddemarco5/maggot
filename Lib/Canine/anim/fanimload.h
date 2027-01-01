//////////////////////////////////////////////////////////////////////////////////////
// fanimload.h - Canine loading of animations: from the file to the structs of the engine.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FANIMLOAD_H_
#define _FANIMLOAD_H_ 1

#include "fang.h"
#include "fanim.h"
#include "fcamanim.h"
#include "fdisc_view.h"


// Both check the file and build what it holds in resource memory, as one block with the
// returned struct at its start. The file isn't needed after that. They return NULL if the
// file is damaged or there isn't enough memory.

// An animation of bones (.mtx). Its name is the one in the file, for the caller to replace.
extern FAnim_t *fanimload_Build( const FDiscView &File, cchar *pszResName );

// An animation of the camera (.cam).
extern FCamAnim_t *fanimload_BuildCam( const FDiscView &File, cchar *pszResName );

#endif
