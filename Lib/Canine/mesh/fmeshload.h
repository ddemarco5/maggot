//////////////////////////////////////////////////////////////////////////////////////
// fmeshload.h - Canine loading of meshes: from the file to the structs of the engine.
//
// TODO: Port the rest of Lib/Fang2/dx/fdx8load.cpp to here. See fmeshload.cpp.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMESHLOAD_H_
#define _FMESHLOAD_H_ 1

#include "fang.h"
#include "fdisc_mesh.h"
#include "fmesh.h"


// What it takes to finish a mesh.
struct FMeshLoad {
	FDiscMesh Disc;					// The mesh as it is in the file
	FMesh_t *pMesh;					// The new mesh, or NULL if there is none
};

// Checks the file and builds a mesh from it, with its textures. The vertex and index buffers
// and the vertices for collisions are left for the caller.
//
// The mesh is in resource memory, and this also allocates fmem that isn't needed afterwards.
// The caller releases both, also if this returns FALSE. File has to outlive pLoad.
extern BOOL fmeshload_Build( const FDiscView &File, cchar *pszResName, FMeshLoad *pLoad );

#endif
