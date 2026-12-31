//////////////////////////////////////////////////////////////////////////////////////
// fmeshload.h - Canine loading of meshes: from the file to the structs of the engine.
//
// TODO: Port the rest of Lib/Fang2/dx/fdx8load.cpp to here. See fmeshload.cpp.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMESHLOAD_H_
#define _FMESHLOAD_H_ 1

#include "fang.h"
#include "fshaders.h"
#include "fdisc_mesh.h"


// What it takes to finish a mesh.
struct FMeshLoad {
	FDiscMesh Disc;					// The mesh as it is in the file
	FShadersMeshLoad_t Shaders;		// For fshaders_Fixup*Registers. Its pMesh is the new mesh
};

// Checks the file and builds a mesh from it. These parts are left for the caller:
//	- the registers of the materials are still those of the file, without their textures
//	- the materials have no nDLHashKey, and the texture layers aren't counted by use
//	- the vertex and index buffers don't exist, and there are no vertices for collisions
//
// The mesh is in resource memory, and the rest of what pLoad refers to in fmem. The caller
// releases both, also if this returns FALSE. File has to outlive pLoad.
extern BOOL fmeshload_Build( const FDiscView &File, cchar *pszResName, FMeshLoad *pLoad );

#endif
