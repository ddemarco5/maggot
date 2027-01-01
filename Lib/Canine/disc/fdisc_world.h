//////////////////////////////////////////////////////////////////////////////////////
// fdisc_world.h - Canine description of a level (.wld) as it is on the disc.
//
// A level file holds a few separate blocks, and the FDiscWorldHeader at its start says
// where they are:
//	- the meshes of the level itself, each of them like a mesh file (fdisc_mesh.h)
//	- what can be seen from where: the FDiscVis block
//	- the objects to put in the level: the FDiscShapes block
//
// For visibility, the level is split into volumes (rooms, more or less). Each volume has
// its own mesh, and is filled by cells, which are convex. Volumes are connected by portals:
// flat openings that can be looked through. A tree of boxes is used to find the cell that
// a point is in.
//
// Offsets are from the start of their block, or for FDiscShapes from the first
// FDiscShape. An offset of 0 means that there is nothing.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDISC_WORLD_H_
#define _FDISC_WORLD_H_ 1

#include "fdisc_mesh.h"
#include "fdisc_view.h"


enum {
	FDISC_VIS_NONE = 0xFFFF,			// For a node, cell or volume that isn't there

	FDISC_VIS_MAX_PORTALS = 4096,
	FDISC_VIS_MAX_VOLUMES = 1024,
	FDISC_VIS_MAX_PORTAL_CORNERS = 4,
	FDISC_VIS_MAX_TREE_DEPTH = 64,		// Nodes from the root to a leaf. The game's reach 10

	FDISC_SHAPE_MAX_LIGHTMAPS = 4
};

// Offsets in here are from the start of the file.
struct FDiscWorldHeader {
	uint32_t nBytes;					// Everything, with this header
	uint32_t nMeshes;
	uint32_t nMeshOffsetsOffset;		// To nMeshes offsets
	uint32_t nMeshSizesOffset;			// To nMeshes sizes in bytes
	uint32_t nMeshBytes;
	uint32_t nVisOffset;				// To a FDiscVisHeader
	uint32_t nVisBytes;
	uint32_t nStreamingOffset;			// Nothing, in the Xbox files
	uint32_t nStreamingBytes;
	uint32_t nShapesOffset;				// To a FDiscShapesHeader
	uint32_t nShapesBytes;				// 0 if there are no objects
};


//////////////////////////////////////////////////////////////////////////////////////
// Visibility:
//////////////////////////////////////////////////////////////////////////////////////

struct FDiscVisHeader {
	uint16_t nPortals;
	uint16_t nCells;
	uint16_t nVolumes;
	uint16_t nLights;
	uint16_t nRootNode;
	uint16_t nNodes;
	uint32_t nNodesOffset;				// To nNodes of FDiscVisNode
	float afAmbientRgb[3];
	float fAmbientIntensity;
	float fFogStart;					// There's no fog if both of these are 0
	float fFogEnd;
	FDiscMotif FogMotif;
	uint32_t nPortalsOffset;			// To nPortals of FDiscVisPortal
	uint32_t nVolumesOffset;			// To nVolumes of FDiscVisVolume
	uint32_t nCellsOffset;				// To nCells of FDiscVisCell
	uint32_t nLightsOffset;				// To nLights of FDiscMeshLight
};

struct FDiscVisNode {
	float afBoxMin[3];
	float afBoxMax[3];
	uint16_t nParent;					// Or FDISC_VIS_NONE, like the others
	uint16_t anChild[2];				// These come after their parent
	uint16_t nCell;
};

// Values of FDiscVisPortal::nFlags.
enum {
	FDISC_VIS_PORTAL_BLOCKS_VIEW = 0x20	// Hides what's behind it. Can have a volume on one side only
};

struct FDiscVisPortal {
	uint16_t nFlags;
	uint16_t nId;						// Which portal this is, counting from 0
	uint16_t anVolume[2];				// On its two sides
	uint8_t anIndexInVolume[2];			// Where this portal is in the lists of those volumes
	uint16_t nCorners;
	float afCorner[FDISC_VIS_MAX_PORTAL_CORNERS][3];
	float afNormal[3];					// Points into the first volume
	FDiscSphere Bounds;
	float fRadiusSquared;				// Gets calculated again when loading
};

struct FDiscVisVolume {
	uint16_t nId;						// Which volume this is, counting from 0
	uint8_t nFlags;
	uint8_t nGap;
	uint32_t anVisitedKey[3];
	FDiscSphere Bounds;
	uint8_t nPortals;
	uint8_t nCells;
	uint16_t nFirstCell;
	int8_t nMemoryCrossedPlanes;
	uint8_t nActiveSteps;				// How many volumes further things stay active
	int8_t nActiveStepDecrement;
	uint8_t nGap2;
	uint8_t anMemoryLists[72];			// 0 on the disc. What's in the volume, once it's loaded
	uint32_t nPortalIndicesOffset;		// To nPortals of uint16_t
	uint32_t nMesh;						// Or FDISC_VIS_NO_MESH
	uint32_t nMemoryUserData;
};

const uint32_t FDISC_VIS_NO_MESH = 0xFFFFFFFF;

struct FDiscVisPlane {
	float afNormal[4];					// The fourth number isn't used
	float afPoint[4];
};

struct FDiscVisCell {
	FDiscSphere Bounds;
	uint16_t nVolume;
	uint8_t nPlanes;
	uint8_t nGap;
	uint32_t nPlanesOffset;				// To nPlanes of FDiscVisPlane
};

struct FDiscVis {
	const FDiscVisHeader *pHeader;
	const FDiscVisNode *pNodes;
	const FDiscVisPortal *pPortals;
	const FDiscVisVolume *pVolumes;
	const FDiscVisCell *pCells;
	const FDiscMeshLight *pLights;

	uint32_t nPortalIndices;			// Of all volumes together
	uint32_t nPlanes;					// Of all cells together
};

// Finds the parts of the visibility block and checks them: that everything is inside the
// block, that all indices are good, and that the tree is one. nMeshes is how many meshes
// the level has. Returns false if anything is wrong.
extern bool fdisc_ReadVis( const FDiscView &Block, uint32_t nMeshes, FDiscVis &Vis );


//////////////////////////////////////////////////////////////////////////////////////
// Objects:
//////////////////////////////////////////////////////////////////////////////////////

struct FDiscShapesHeader {
	uint32_t nShapes;					// This many FDiscShape follow
	uint8_t anGap[12];
};

// Values of FDiscShape::nType, with the struct at nShapeOffset.
enum FDiscShapeType {
	FDISC_SHAPE_POINT,					// None
	FDISC_SHAPE_LINE,					// FDiscShapeLine
	FDISC_SHAPE_SPLINE,					// FDiscShapeSpline
	FDISC_SHAPE_BOX,					// FDiscShapeBox
	FDISC_SHAPE_SPHERE,					// FDiscShapeSphere
	FDISC_SHAPE_CYLINDER,				// FDiscShapeCylinder
	FDISC_SHAPE_MESH,					// FDiscShapeMesh

	FDISC_SHAPE_TYPE_COUNT
};

struct FDiscShape {
	uint32_t nType;
	uint32_t nShapeOffset;
	float afOrientation[4][3];			// As three axes and a position
	int32_t nParent;					// The shape it's attached to, or -1
	uint32_t nGameDataOffset;			// To a FDiscGameData (fdisc_gamedata.h)
};

struct FDiscShapeLine {
	float fLength;
};

struct FDiscShapeSpline {
	uint32_t nPoints;
	uint32_t nClosed;					// Not 0 if the last point is connected to the first
	uint32_t nPointsOffset;				// To nPoints of float[3]
};

struct FDiscShapeBox {
	float afSize[3];
};

struct FDiscShapeSphere {
	float fRadius;
};

struct FDiscShapeCylinder {
	float fRadius;
	float fLength;
};

struct FDiscShapeMesh {
	uint32_t nNameOffset;				// Text that ends with a 0, like the next ones
	uint32_t anLightmapNameOffset[FDISC_SHAPE_MAX_LIGHTMAPS];
	uint16_t anLightmapMotif[FDISC_SHAPE_MAX_LIGHTMAPS];
	uint32_t nFlags;
	float fCullDistanceSquared;
	float afTintRgb[3];
	uint8_t nColorStreams;
	uint8_t anGap[3];
	uint32_t nColorStreamsOffset;		// To nColorStreams of FDiscColorStream
};

// Baked light: a colour for each vertex of one of the mesh's vertex buffers.
struct FDiscColorStream {
	uint16_t nVertexBuffer;
	uint16_t nColors;
	uint32_t nColorsOffset;				// To nColors of uint32_t
};

struct FDiscShapes {
	FDiscView Data;						// What the offsets are for
	const FDiscShape *pShapes;
	uint32_t nShapes;

	uint32_t nSplines;
	uint32_t nMeshes;
	uint32_t nColorStreams;				// Of all meshes together
};

// Finds the parts of the objects block and checks them, like fdisc_ReadVis. Of the game data
// it only checks that it's inside the block. fdisc_CheckGameData does the rest.
extern bool fdisc_ReadShapes( const FDiscView &Block, FDiscShapes &Shapes );


static_assert( sizeof( FDiscWorldHeader ) == 44, "wrong disc layout" );
static_assert( offsetof( FDiscVisHeader, nNodesOffset ) == 12, "wrong disc layout" );
static_assert( offsetof( FDiscVisHeader, nPortalsOffset ) == 60, "wrong disc layout" );
static_assert( sizeof( FDiscVisHeader ) == 76, "wrong disc layout" );
static_assert( sizeof( FDiscVisNode ) == 32, "wrong disc layout" );
static_assert( offsetof( FDiscVisPortal, afCorner ) == 12, "wrong disc layout" );
static_assert( sizeof( FDiscVisPortal ) == 92, "wrong disc layout" );
static_assert( offsetof( FDiscVisVolume, nPortals ) == 32, "wrong disc layout" );
static_assert( offsetof( FDiscVisVolume, nPortalIndicesOffset ) == 112, "wrong disc layout" );
static_assert( sizeof( FDiscVisVolume ) == 124, "wrong disc layout" );
static_assert( sizeof( FDiscVisPlane ) == 32, "wrong disc layout" );
static_assert( sizeof( FDiscVisCell ) == 24, "wrong disc layout" );
static_assert( sizeof( FDiscShapesHeader ) == 16, "wrong disc layout" );
static_assert( offsetof( FDiscShape, nParent ) == 56, "wrong disc layout" );
static_assert( sizeof( FDiscShape ) == 64, "wrong disc layout" );
static_assert( sizeof( FDiscShapeSpline ) == 12, "wrong disc layout" );
static_assert( offsetof( FDiscShapeMesh, nFlags ) == 28, "wrong disc layout" );
static_assert( offsetof( FDiscShapeMesh, nColorStreams ) == 48, "wrong disc layout" );
static_assert( sizeof( FDiscShapeMesh ) == 56, "wrong disc layout" );
static_assert( sizeof( FDiscColorStream ) == 8, "wrong disc layout" );

#endif
