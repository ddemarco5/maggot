//////////////////////////////////////////////////////////////////////////////////////
// fmeshbuffers.h - Canine description of a mesh's vertices and triangles.
//
// This is what the loader, the collision code and every renderer know about the buffers of
// a mesh. The buffers themselves are in FRenderMesh, which each renderer defines for itself.
// So there must be nothing in here that only one graphics API has.
//
// The old renderer and the collision code read these structs, so some names are still the
// ones they expect. They can change in the Canine pivot.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMESHBUFFERS_H_
#define _FMESHBUFFERS_H_ 1

#include "fang.h"
#include "fmath.h"


// The renderer's part of a mesh. Direct3D 9 has it in dx/fdx8mesh.h.
struct FRenderMesh;


// What a vertex consists of, in this order. The files have these numbers.
// Positions and normals are 3 floats, and a pair of texture coordinates is 2. A color is 4
// bytes: blue, green, red, alpha.
enum FMeshVtxFormat_e {
	FMESHVTX_UV1,					// Position, normal, color, 1 pair
	FMESHVTX_UV2,					// Position, normal, color, 2 pairs
	FMESHVTX_BONES_UV1,				// Position, 3 bone weights, normal, color, 1 pair
	FMESHVTX_BONES_UV2,				// Position, 3 bone weights, normal, color, 2 pairs
	FMESHVTX_SCREEN_UV2,			// Position on the screen and 1/w, 2 colors, 2 pairs
	FMESHVTX_COLOR,					// Position, color
	FMESHVTX_COLOR_UV1,				// Position, color, 1 pair

	FMESHVTX_COUNT
};

// Returns 0 if there is no such format.
constexpr u32 fmeshbuffers_GetVertexBytes( s32 nFormat ) {
	switch( nFormat ) {
		case FMESHVTX_UV1:			return 36;
		case FMESHVTX_UV2:			return 44;
		case FMESHVTX_BONES_UV1:	return 48;
		case FMESHVTX_BONES_UV2:	return 56;
		case FMESHVTX_SCREEN_UV2:	return 40;
		case FMESHVTX_COLOR:		return 16;
		case FMESHVTX_COLOR_UV1:	return 24;
	}
	return 0;
}


// Triangles that share their edges. It has two more indices than triangles.
// The same in memory as in the file.
struct FMeshStrip {
	u8 nTriCount;
	u8 nUnused;
	u16 nStartVindex;				// The first index, in the index buffer
	u16 nVtxIndexMin;				// The indices are from this one on,
	u16 nVtxIndexRange;				// and there are this many they could be
};

// Separate triangles, with three indices each. The same in memory as in the file.
struct FMeshTriList {
	u16 nTriCount;
	u16 nStartVindex;
	u16 nVtxIndexMin;
	u16 nVtxIndexRange;
};

// Flags of a cluster
enum {
	FMESHCLUSTER_FACES_AWAY_FROM_SUN = 0x01,	// The level's directional light can't reach it
};

// Triangles that are drawn together
struct FMeshCluster {
	u16 nStripCount;
	u8 nFlags;
	u8 nSegmentIdx;
	u8 nVBIndex;					// The vertex buffer
	u8 nIBIndex;					// The index buffer
	u8 nPartID;
	u8 nLODID;
	FMeshTriList TriList;			// The triangles that aren't in a strip
	FMeshStrip *paStripBuffer;		// nStripCount of them
};

// All that is drawn with one material. FMeshMaterial_t::pPlatformData points to it.
struct FMeshDrawInfo {
	FMeshCluster *aCluster;
	u32 nClusterCount;
};

// What is in a vertex buffer
struct FMeshVtxBuffer {
	u32 nVtxCount;
	u16 nBytesPerVertex;
	u16 nLMTCCount;					// Pairs of lightmap coordinates for each vertex. They have a buffer of their own
	s8 nInfoIndex;					// One of FMESHVTX_*
};

// FMesh_t::pMeshIS points to this.
struct FMeshBuffers {
	u8 nVBCount;
	u8 nIBCount;
	FMeshVtxBuffer *aVB;			// nVBCount of them
	u16 *anIndicesCount;			// nIBCount of them: the indices in each index buffer, which are u16
	CFVec3 **apCollVertBuffer;		// The positions of each vertex buffer again, for collisions
	FRenderMesh *pRenderMesh;		// Made by the renderer, after everything else. NULL until then
};

#endif
