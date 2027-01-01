//////////////////////////////////////////////////////////////////////////////////////
// fparticleload.h - Canine loading of particle effects: from the file to the engine's struct.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FPARTICLELOAD_H_
#define _FPARTICLELOAD_H_ 1

#include "fang.h"
#include "fparticle.h"
#include "fdisc_view.h"


// Checks the file and copies it into a new FParticleDef_t in resource memory. The texture,
// the sound handle and the lists are left for the caller, and are 0 until then. hSound shares
// its memory with szSoundFxName, which the caller needs to look the sound up first.
//
// Returns NULL if the file is damaged or there isn't enough memory.
extern FParticleDef_t *fparticleload_Build( const FDiscView &File, cchar *pszResName );

#endif
