//////////////////////////////////////////////////////////////////////////////////////
// fdisc_mesh.h - Canine description of a mesh (.ape) as it is on the disc.
//
// A mesh is a file of its own, or a part of a world file. Offsets are from the start of
// the mesh, also inside a world file. An offset of 0 means that there is nothing.
//
// What gets drawn is split up by material. A material has clusters, and a cluster is
// some triangles from one index buffer and one vertex buffer that move with the same
// segment. Collisions use the same vertices, but have triangles of their own, sorted
// into trees of ever smaller hulls.
//
// The header is followed by everything that's needed for as long as the mesh is loaded.
// The contents of the vertex and index buffers are at the end, from nBuffersOffset.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDISC_MESH_H_
#define _FDISC_MESH_H_ 1

#include "fdisc_view.h"


enum {
	FDISC_MESH_NONE = 0xFF,				// For a bone or texture layer that isn't there

	FDISC_MESH_MAX_LODS = 8,
	FDISC_MESH_MAX_ROOT_POINTS = 24,
	FDISC_MESH_MAX_TREE_DEPTH = 64		// Nodes from the root to a leaf. The game's reach 20
};

struct FDiscSphere {
	float fRadius;
	float afCenter[3];
};

struct FDiscMeshHeader {
	char szName[16];
	FDiscSphere Bounds;
	float afBoxMin[3];
	float afBoxMax[3];

	uint16_t nFlags;
	uint16_t nCollisionMask;			// Those of all trees together

	uint8_t nMovingBones;				// The first ones, which vertices or lights move with
	uint8_t nRootBone;					// Or FDISC_MESH_NONE
	uint8_t nBones;
	uint8_t nSegments;
	uint8_t nTexLayers;
	uint8_t anMemoryCounts[2];			// Only used in memory
	uint8_t nLights;
	uint8_t nMaterials;
	uint8_t nTrees;
	uint8_t nLods;
	uint8_t nShadowLodBias;
	float afLodDistance[FDISC_MESH_MAX_LODS];

	uint32_t nSegmentsOffset;			// To nSegments of FDiscMeshSegment
	uint32_t nBonesOffset;				// To nBones of FDiscMeshBone
	uint32_t nLightsOffset;				// To nLights of FDiscMeshLight
	uint32_t nChildBonesOffset;			// To a byte for each child of each bone
	uint32_t nMaterialsOffset;			// To nMaterials of FDiscMeshMaterial
	uint32_t nTreesOffset;				// To nTrees of FDiscMeshTree
	uint32_t nTexLayersOffset;			// To nTexLayers of FDiscMeshTexLayer
	uint32_t nBufferInfoOffset;			// To the FDiscMeshBufferInfo
};

struct FDiscMeshSegment {
	FDiscSphere Bounds;
	uint8_t nBones;						// More than 1 if its vertices are blended between bones
	uint8_t anBone[4];					// Only the first nBones mean something
	uint8_t anGap[3];
};

struct FDiscMeshBone {
	char szName[32];
	float afBoneToModel[4][4];			// At rest, as the three axes and the position
	float afModelToBone[4][4];
	float afParentToBone[4][4];
	float afBoneToParent[4][4];
	FDiscSphere Bounds;
	uint8_t nParent;					// Or FDISC_MESH_NONE
	uint8_t nChildren;
	uint8_t nFirstChild;				// In the list at nChildBonesOffset
	uint8_t nFlags;
	uint8_t nPart;
	uint8_t anGap[11];
};

// A colour, or one that the game looks up each frame.
struct FDiscMotif {
	float afRgba[4];
	uint32_t nMotif;
};

struct FDiscMeshLight {
	char szName[16];
	char szProjectedTexture[16];
	char szCoronaTexture[16];
	uint32_t nFlags;
	uint16_t nId;
	uint8_t nType;
	uint8_t nBone;						// The bone it's on, or FDISC_MESH_NONE
	float fIntensity;
	FDiscMotif Motif;
	FDiscSphere Reach;
	float afOrientation[4][3];			// As three axes and a position
	float fInnerAngle;
	float fOuterAngle;
	float fCoronaScale;
};

// Values of FDiscMeshMaterial::nFlags for what fades with the angle it's seen from.
// These materials use nFacingBone.
enum {
	FDISC_MESH_ANGULAR_GLOW = 0x40,
	FDISC_MESH_ANGULAR_ALPHA = 0x80
};

struct FDiscMeshMaterial {
	uint32_t nLightRegistersOffset;		// To numbers for the shaders. How many there are and
	uint32_t nSurfaceRegistersOffset;	// what they mean depends on the shader. Some of them
										// are offsets to a FDiscTexInst or FDiscMotif
	uint8_t nLightShader;
	uint8_t nSpecularShader;
	uint16_t nSurfaceShader;
	uint32_t nPartMask;
	uint32_t nDrawInfoOffset;			// To the FDiscMeshDrawInfo

	uint8_t nLodMask;
	uint8_t nDepthBias;
	uint8_t nBaseUvSets;
	uint8_t nLightmapUvSets;
	uint8_t anTexLayer[4];				// Or FDISC_MESH_NONE

	float fFacingAngle;
	int8_t anFacingNormal[3];
	uint8_t nFacingBone;				// Or FDISC_MESH_NONE
	uint8_t nRadius;
	uint8_t nGap;
	uint16_t nFlags;
	uint32_t nMemoryDrawKey;			// Only used in memory
	float afTint[3];
	float afCenter[3];
	uint32_t nMemoryHash;				// Only used in memory
};

struct FDiscMeshTexLayer {
	uint8_t nId;						// The same as in the FDiscTexInst that it's for
	uint8_t nFlags;
	uint8_t nPages;						// For a texture that flips between several
	uint8_t nFramesPerPage;
	uint32_t nMemoryPointer;			// Only used in memory
	float afScroll[2];
	float fRotation;
	uint8_t anRotationCenter[2];
	uint8_t anGap[2];
};

// A texture and how to use it. Materials can share one.
struct FDiscTexInst {
	uint32_t anMemoryPointers[3];		// Only used in memory
	uint8_t nMemoryBuffer;				// Only used in memory
	uint8_t anGap1[3];
	uint32_t nFlags;
	float fMipmapBias;
	uint16_t nNameOffset;				// To the texture's name, which ends with a 0
	uint8_t nTexLayer;					// The nId of a FDiscMeshTexLayer, or FDISC_MESH_NONE
	uint8_t nGap2;
};

struct FDiscMeshDrawInfo {
	uint32_t nClustersOffset;			// To nClusters of FDiscMeshCluster
	uint32_t nClusters;
};

struct FDiscMeshTriangles {
	uint16_t nTriangles;
	uint16_t nFirstIndex;				// In the index buffer. There are three for each triangle
	uint16_t nMinVertex;				// The indices are from nMinVertex on,
	uint16_t nVertices;					// and there are nVertices they could be
};

struct FDiscMeshStrip {
	uint8_t nTriangles;
	uint8_t nGap;
	uint16_t nFirstIndex;				// In the index buffer. There are two more than triangles
	uint16_t nMinVertex;
	uint16_t nVertices;
};

struct FDiscMeshCluster {
	uint16_t nStrips;
	uint8_t nFlags;
	uint8_t nSegment;
	uint8_t nVertexBuffer;
	uint8_t nIndexBuffer;
	uint8_t nPart;
	uint8_t nLod;
	uint32_t nMemoryPointer;			// Only used in memory
	FDiscMeshTriangles Triangles;		// Those that aren't in a strip
	uint32_t nStripsOffset;				// To nStrips of FDiscMeshStrip
};

struct FDiscMeshBufferInfo {
	uint16_t nFlags;
	uint8_t nVertexBuffers;
	uint8_t nIndexBuffers;
	uint32_t nBuffersOffset;			// To where the contents of the buffers start
	FDiscSphere Bounds;
	uint32_t nMemoryPointer1;			// Only used in memory
	uint32_t nVertexBuffersOffset;		// To nVertexBuffers of FDiscMeshVertexBuffer
	uint32_t nMemoryPointer2;			// Only used in memory
	uint32_t nIndexCountsOffset;		// To nIndexBuffers of uint16_t: the number of indices
	uint32_t nIndexBuffersOffset;		// To nIndexBuffers of uint32_t: offsets to them
};

struct FDiscMeshVertexBuffer {
	uint32_t anMemoryPointers1[2];		// Only used in memory
	uint32_t nVertices;
	uint16_t nVertexBytes;
	uint16_t nLightmapUvs;				// Pairs for each vertex
	uint32_t nLightmapUvsOffset;		// To nVertices * nLightmapUvs of float[2], or 0
	uint32_t nTangentsOffset;			// To nVertices of float[6], or 0
	int8_t nFormat;						// An index into the program's list of vertex formats
	uint8_t anMemoryFlags[3];			// Only used in memory
	uint32_t anMemory[4];				// Only used in memory
	uint32_t nVerticesOffset;			// To the vertices, which all start with a position
};

struct FDiscMeshTree {
	uint8_t nFlags;
	uint8_t nSegment;
	uint16_t nCollisionMask;			// Those of all nodes together
	uint8_t nFractionBits;
	uint8_t nHullType;					// Of the nodes. See fdisc_GetMeshHullAxes
	uint16_t nNodes;
	uint32_t nNodesOffset;				// To nNodes of FDiscMeshNode. The first is the root
	uint8_t anGap[2];
	uint8_t nRootHullType;
	uint8_t nRootPoints;
	uint32_t nRootPointsOffset;			// To nRootPoints of float[3], the root hull's corners
	FDiscSphere Bounds;
	float afCapsuleStart[3];
	float afCapsuleEnd[3];
	float fCapsuleRadius;
	uint32_t nRangesOffset;				// To a FDiscMeshRange for each axis of each node's hull
};

// A leaf has triangles. The other nodes have two children, one after the other, which
// come later in the array.
struct FDiscMeshNode {
	uint32_t nPacketsOffset;			// To nPackets of FDiscMeshPacket, or 0 if it's no leaf
	uint32_t nTrianglesOffset;			// To three uint16_t for each triangle, the vertices, and
										// then, 4-byte aligned, a float[3] for each, the normal
	uint16_t nCollisionMask;
	uint16_t nFirstRange;
	uint8_t nPackets;					// Can be anything if it's no leaf
	uint8_t nGap;
	uint16_t nTrianglesOrChild;			// Number of triangles of a leaf, or the first child
};

// Triangles of a leaf that are alike and use the same vertex buffer. A leaf's packets
// follow each other, so its normals are used up in order.
struct FDiscMeshPacket {
	uint16_t nCollisionMask;
	uint16_t nCollisionType;
	uint16_t nFirstIndex;				// Within the leaf
	uint8_t nVertexBuffer;
	uint8_t nTriangles;
};

// What a hull covers along one axis.
struct FDiscMeshRange {
	float fMin;
	float fMax;
};

static_assert( offsetof( FDiscMeshHeader, nFlags ) == 56, "wrong disc layout" );
static_assert( offsetof( FDiscMeshHeader, afLodDistance ) == 72, "wrong disc layout" );
static_assert( sizeof( FDiscMeshHeader ) == 136, "wrong disc layout" );
static_assert( sizeof( FDiscMeshSegment ) == 24, "wrong disc layout" );
static_assert( offsetof( FDiscMeshBone, nParent ) == 304, "wrong disc layout" );
static_assert( sizeof( FDiscMeshBone ) == 320, "wrong disc layout" );
static_assert( sizeof( FDiscMotif ) == 20, "wrong disc layout" );
static_assert( offsetof( FDiscMeshLight, nFlags ) == 48, "wrong disc layout" );
static_assert( sizeof( FDiscMeshLight ) == 156, "wrong disc layout" );
static_assert( offsetof( FDiscMeshMaterial, nLodMask ) == 20, "wrong disc layout" );
static_assert( offsetof( FDiscMeshMaterial, nMemoryDrawKey ) == 40, "wrong disc layout" );
static_assert( sizeof( FDiscMeshMaterial ) == 72, "wrong disc layout" );
static_assert( sizeof( FDiscMeshTexLayer ) == 24, "wrong disc layout" );
static_assert( offsetof( FDiscTexInst, nFlags ) == 16, "wrong disc layout" );
static_assert( sizeof( FDiscTexInst ) == 28, "wrong disc layout" );
static_assert( sizeof( FDiscMeshDrawInfo ) == 8, "wrong disc layout" );
static_assert( sizeof( FDiscMeshTriangles ) == 8, "wrong disc layout" );
static_assert( sizeof( FDiscMeshStrip ) == 8, "wrong disc layout" );
static_assert( offsetof( FDiscMeshCluster, Triangles ) == 12, "wrong disc layout" );
static_assert( offsetof( FDiscMeshCluster, nStripsOffset ) == 20, "wrong disc layout" );
static_assert( sizeof( FDiscMeshCluster ) == 24, "wrong disc layout" );
static_assert( offsetof( FDiscMeshBufferInfo, nVertexBuffersOffset ) == 28, "wrong disc layout" );
static_assert( offsetof( FDiscMeshBufferInfo, nIndexCountsOffset ) == 36, "wrong disc layout" );
static_assert( sizeof( FDiscMeshBufferInfo ) == 44, "wrong disc layout" );
static_assert( offsetof( FDiscMeshVertexBuffer, nFormat ) == 24, "wrong disc layout" );
static_assert( offsetof( FDiscMeshVertexBuffer, nLightmapUvsOffset ) == 16, "wrong disc layout" );
static_assert( offsetof( FDiscMeshVertexBuffer, nVerticesOffset ) == 44, "wrong disc layout" );
static_assert( sizeof( FDiscMeshVertexBuffer ) == 48, "wrong disc layout" );
static_assert( offsetof( FDiscMeshTree, Bounds ) == 20, "wrong disc layout" );
static_assert( sizeof( FDiscMeshTree ) == 68, "wrong disc layout" );
static_assert( sizeof( FDiscMeshNode ) == 16, "wrong disc layout" );
static_assert( sizeof( FDiscMeshPacket ) == 8, "wrong disc layout" );
static_assert( sizeof( FDiscMeshRange ) == 8, "wrong disc layout" );


// An array whose count is 0 is NULL here, whatever its offset is.
struct FDiscMesh {
	const FDiscMeshHeader *pHeader;
	const FDiscMeshSegment *pSegments;
	const FDiscMeshBone *pBones;
	const uint8_t *pChildBones;
	const FDiscMeshLight *pLights;
	const FDiscMeshMaterial *pMaterials;
	const FDiscMeshTexLayer *pTexLayers;
	const FDiscMeshTree *pTrees;

	const FDiscMeshBufferInfo *pBufferInfo;
	const FDiscMeshVertexBuffer *pVertexBuffers;
	const uint16_t *pIndexCounts;
	const uint32_t *pIndexBufferOffsets;

	// How much there is of everything that is further down.
	uint32_t nChildBones;
	uint32_t nClusters;
	uint32_t nStrips;
	uint32_t nNodes;
	uint32_t nPackets;
	uint32_t nRanges;
	uint32_t nRootPoints;
	uint32_t nTriangleBytes;			// See fdisc_GetMeshTriangleBytes
};

// Finds the parts of a mesh. Returns false if something isn't all there, or if something
// refers to a bone, vertex or anything else that the mesh doesn't have. When it returns
// true, everything that an offset in the structs above leads to is safe to read, except
// for the shaders' registers. Only the program knows how to read those. It also has to
// check nFormat and that nVertexBytes fits it.
extern bool fdisc_ReadMesh( const FDiscView &File, FDiscMesh *pMesh );

// The number of axes that a type of hull is measured along, or 0 for one that the game's
// meshes don't use.
inline uint32_t fdisc_GetMeshHullAxes( uint32_t nHullType ) {
	return nHullType == 0 ? 3 : nHullType == 1 ? 7 : 0;
}

// What a leaf's nTrianglesOffset leads to.
inline uint32_t fdisc_GetMeshTriangleBytes( uint32_t nTriangles ) {
	const uint32_t nIndexBytes = nTriangles * 3 * 2;
	return ( nIndexBytes + 3 ) / 4 * 4 + nTriangles * 3 * 4;
}

#endif
