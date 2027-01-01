//////////////////////////////////////////////////////////////////////////////////////
// fworldload.h - Canine loading of levels: from the file to the structs of the engine.
//
// Both functions get one block of a level file (fdisc_world.h). They return NULL or FALSE
// if the block is damaged or there isn't enough memory, and then nothing stays allocated.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FWORLDLOAD_H_
#define _FWORLDLOAD_H_ 1

#include "fang.h"
#include "fvis.h"
#include "fworld.h"
#include "fdisc_view.h"


// Checks the visibility block and builds a FVisData_t in resource memory. The block isn't
// needed after that. nMeshes is how many meshes the level has. They aren't loaded yet, so
// every FVisVolume_t::pWorldGeo is the number of its mesh, or FVIS_INVALID_GEO_ID, for
// fvis_ResolveLoadedVolumeMeshes to replace.
extern FVisData_t *fworldload_BuildVis( const FDiscView &Block, u32 nMeshes, cchar *pszResName );

// Checks the objects block and builds an array of CFWorldShapeInit for it in frame memory.
// The array points at the names, points, colors and game data inside the block, so the block
// has to stay for as long as the array. The engine marks the game data that it has seen,
// so the block must be writable.
extern BOOL fworldload_BuildShapes( void *pBlock, u32 nBytes, cchar *pszResName, CFWorldShapeInit **ppShapes, u32 *pnShapes );

#endif
