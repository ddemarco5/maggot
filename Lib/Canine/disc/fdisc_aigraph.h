//////////////////////////////////////////////////////////////////////////////////////
// fdisc_aigraph.h - Canine description of a level's path data (.gt) as it is on the disc.
//
// The AI finds its way through a level on a graph. Its points (verts) are places to walk or
// fly to, and its edges connect them. Each vert holds the edges that start there, so a
// way back is an edge of the other vert. There can also be points of interest, which are
// good places to stand, each inside the volume of a vert or an edge.
//
// Verts and points of interest hold no pointers, so they can be used where they were loaded.
// The header does, so it can't. In the file, those are left over from the program that
// saved it. Everything comes in a fixed order instead:
//
//		FDiscAiGraphHeader
//		FDiscAiVert			nVerts
//		FDiscAiPoi			nPois
//		uint32_t			nHazardNames, left over as well
//		char				nHazardNames texts, each ending with a 0
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDISC_AIGRAPH_H_
#define _FDISC_AIGRAPH_H_ 1

#include "fdisc_view.h"


enum {
	FDISC_AIGRAPH_EDGES_PER_VERT = 5,
	FDISC_AIGRAPH_FREE_VERT = 0xfd,		// In nEdges: the vert isn't used. Vert 0 never is
	FDISC_AIGRAPH_FREE_POI = 0x80		// In nFlags: the point of interest isn't used
};

struct FDiscAiGraphHeader {
	uint16_t nVerts;
	uint16_t nPois;
	uint16_t nMaxVerts;					// Only for the graph editor, like nMaxPois
	uint16_t nMaxPois;
	uint16_t nHazardNames;
	uint16_t nGap;
	uint32_t anLeftOver[6];
	uint32_t anGap[3];
};

struct FDiscAiEdge {
	uint16_t nToVert;
	uint16_t nFlags;
	float fLength;
	float fHeight;
	float fHalfWidth;
	uint8_t nHazard;					// A door or a lift. The game looks it up when the level starts
	uint8_t nId;
	uint8_t nRise;
	uint8_t nGap;
};

struct FDiscAiVert {
	float afPosition[4];				// The last one isn't used
	float fRadius;
	float fHeight;
	uint8_t nEdges;						// Or FDISC_AIGRAPH_FREE_VERT
	uint8_t nFlags;
	uint8_t nSubGraph;
	uint8_t nHazard;
	FDiscAiEdge aEdges[FDISC_AIGRAPH_EDGES_PER_VERT];
};

struct FDiscAiPoi {
	uint16_t nOwner;					// Bits 0-11 are the vert. Bit 15 is set for an edge of it, which is in bits 12-14
	uint16_t nVisible;
	int8_t anOffset[3];
	uint8_t nFlags;
	uint32_t anGap[2];
};

struct FDiscAiGraph {
	const FDiscAiGraphHeader *pHeader;
	const FDiscAiVert *pVerts;
	const FDiscAiPoi *pPois;
	const char *pszHazardNames;			// The first one. Each of the others starts after the 0 of the last
};

// Checks that everything is there, that edges lead to verts that are used and have a way back,
// and that points of interest belong to a vert that is used. Returns false if anything is wrong.
extern bool fdisc_ReadAiGraph( const FDiscView &File, FDiscAiGraph &Graph );


static_assert( sizeof( FDiscAiGraphHeader ) == 48, "wrong disc layout" );
static_assert( sizeof( FDiscAiEdge ) == 20, "wrong disc layout" );
static_assert( offsetof( FDiscAiVert, aEdges ) == 28, "wrong disc layout" );
static_assert( sizeof( FDiscAiVert ) == 128, "wrong disc layout" );
static_assert( sizeof( FDiscAiPoi ) == 16, "wrong disc layout" );

#endif
