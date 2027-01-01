//////////////////////////////////////////////////////////////////////////////////////
// fdx8mesh.h - Fang mesh module (DX8 version).
//
// Author: Steve Ranck     
//////////////////////////////////////////////////////////////////////////////////////
// THIS CODE IS PROPRIETARY PROPERTY OF SWINGIN' APE STUDIOS, INC.
// Copyright (c) 2000
//
// The contents of this file may not be disclosed to third
// parties, copied or duplicated in any form, in whole or in part,
// without the prior written permission of Swingin' Ape Studios, Inc.
//////////////////////////////////////////////////////////////////////////////////////
// Modification History:
//
// Date     Who         Description
// -------- ----------  --------------------------------------------------------------
// 09/13/00 Ranck       Created.
// 08/15/02	Lafleur		Adapted for PASM created mesh and kDOP collision data
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDX8MESH_H_
#define _FDX8MESH_H_ 1

#include "fang.h"
#include "fdx8.h"
#include "fdata.h"
#include "fmesh.h"
#include "fmeshbuffers.h"


struct FDX8VB_t;


// PC port: what the loader and the collision code need is in Lib/Canine/mesh/fmeshbuffers.h
// now. These are the names that the code in this folder knows it by.
typedef FMeshStrip FDX8MeshStrip_t;
typedef FMeshTriList FDX8MeshTriList_t;
typedef FMeshCluster FDX8MeshCluster_t;
typedef FMeshDrawInfo FDX8MeshMaterial_t;

enum
{
	CLUSTER_FACING_OPP_DIR_LIGHT = FMESHCLUSTER_FACES_AWAY_FROM_SUN,	// The polys in this cluster are facing away from the directional light
};


// PC port: the Direct3D part of a mesh (FMeshBuffers::pRenderMesh). fdx8load.cpp makes it.
struct FRenderMesh
{
	FDX8VB_t				*aVB;		// FMeshBuffers::nVBCount vertex buffers
	IDirect3DIndexBuffer8	**apDXIB;	// FMeshBuffers::nIBCount index buffers (arrays of u16s), or NULLs
};



extern BOOL fdx8mesh_ModuleStartup( void );
extern void fdx8mesh_ModuleShutdown( void );

extern FMeshCullDir_e fmesh_GetCullDir( void );
extern void fmesh_FlipCullDir( BOOL bFlip );

//===================================================================================================================


#endif

