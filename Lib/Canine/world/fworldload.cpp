//////////////////////////////////////////////////////////////////////////////////////
// fworldload.cpp - Canine loading of levels: from the file to the structs of the engine.
//
// TODO: Port the rest of the level loading to Canine. For now the work is split. This file
// checks two blocks of the level file and builds their structs. Still in Lib/Fang2 are
//	- fresload.cpp: reading the file, loading the level's meshes, and the order of it all
//	- fvis.cpp (fvis_CreateVisData): the lists of each volume, the lights, and the flag of
//	  each portal for the largest part of its normal
//	- Fworld.cpp (fworld_CreateGameObjects): handing the objects to the game
//////////////////////////////////////////////////////////////////////////////////////

#include "fworldload.h"

#include <cstddef>
#include <cstring>

#include "fdisc_world.h"
#include "fres.h"


// Checks fdisc_world.h. Structs without pointers are the same in memory as in the file, and
// get copied or used where they are. The others are only the same when pointers have 4 bytes.
#define SAME( Type, Field, DiscType, DiscField )	\
	static_assert( offsetof( Type, Field ) == offsetof( DiscType, DiscField ), "fdisc_world.h is wrong" )
#define SAME_SIZE( Type, DiscType )	\
	static_assert( sizeof(Type) == sizeof(DiscType), "fdisc_world.h is wrong" )
#define SAME_IN_32_BIT( Type, Field, DiscType, DiscField )	\
	static_assert( sizeof(void *) != 4 || offsetof( Type, Field ) == offsetof( DiscType, DiscField ), "fdisc_world.h is wrong" )
#define SAME_SIZE_IN_32_BIT( Type, DiscType )	\
	static_assert( sizeof(void *) != 4 || sizeof(Type) == sizeof(DiscType), "fdisc_world.h is wrong" )

static_assert( FVIS_MAX_PORTAL_COUNT == FDISC_VIS_MAX_PORTALS, "fdisc_world.h is wrong" );
static_assert( FVIS_MAX_VOLUME_COUNT == FDISC_VIS_MAX_VOLUMES, "fdisc_world.h is wrong" );
static_assert( FVIS_MAX_PORTAL_VERTS == FDISC_VIS_MAX_PORTAL_CORNERS, "fdisc_world.h is wrong" );
static_assert( FVIS_INVALID_NODE_ID == FDISC_VIS_NONE, "fdisc_world.h is wrong" );
static_assert( (int)FVIS_PORTAL_FLAG_ANTIPORTAL == FDISC_VIS_PORTAL_BLOCKS_VIEW, "fdisc_world.h is wrong" );

SAME_IN_32_BIT( FVisData_t, CellTree.paNodes, FDiscVisHeader, nNodesOffset );
SAME_IN_32_BIT( FVisData_t, FogMotif, FDiscVisHeader, FogMotif );
SAME_IN_32_BIT( FVisData_t, paPortals, FDiscVisHeader, nPortalsOffset );
SAME_IN_32_BIT( FVisData_t, paVolumes, FDiscVisHeader, nVolumesOffset );
SAME_IN_32_BIT( FVisData_t, paCells, FDiscVisHeader, nCellsOffset );
SAME_IN_32_BIT( FVisData_t, paLights, FDiscVisHeader, nLightsOffset );
SAME_SIZE_IN_32_BIT( FVisData_t, FDiscVisHeader );

SAME( FVisCellTreeNode_t, AABB.vMaxXYZ, FDiscVisNode, afBoxMax );
SAME( FVisCellTreeNode_t, nParentNodeIdx, FDiscVisNode, nParent );
SAME( FVisCellTreeNode_t, nChildNodeIdx1, FDiscVisNode, anChild );
SAME( FVisCellTreeNode_t, nContainedCellIdx, FDiscVisNode, nCell );
SAME_SIZE( FVisCellTreeNode_t, FDiscVisNode );

SAME( FVisPortal_t, nPortalID, FDiscVisPortal, nId );
SAME( FVisPortal_t, anAdjacentVolume, FDiscVisPortal, anVolume );
SAME( FVisPortal_t, anIdxInVolume, FDiscVisPortal, anIndexInVolume );
SAME( FVisPortal_t, nVertCount, FDiscVisPortal, nCorners );
SAME( FVisPortal_t, avVertices, FDiscVisPortal, afCorner );
SAME( FVisPortal_t, vNormal, FDiscVisPortal, afNormal );
SAME( FVisPortal_t, spBoundingWS, FDiscVisPortal, Bounds );
SAME( FVisPortal_t, fBoundingRadiusSq, FDiscVisPortal, fRadiusSquared );
SAME_SIZE( FVisPortal_t, FDiscVisPortal );

SAME_IN_32_BIT( FVisVolume_t, Key, FDiscVisVolume, anVisitedKey );
SAME_IN_32_BIT( FVisVolume_t, spBoundingWS, FDiscVisVolume, Bounds );
SAME_IN_32_BIT( FVisVolume_t, nPortalCount, FDiscVisVolume, nPortals );
SAME_IN_32_BIT( FVisVolume_t, nCellCount, FDiscVisVolume, nCells );
SAME_IN_32_BIT( FVisVolume_t, nCellFirstIdx, FDiscVisVolume, nFirstCell );
SAME_IN_32_BIT( FVisVolume_t, nActiveAdjacentSteps, FDiscVisVolume, nActiveSteps );
SAME_IN_32_BIT( FVisVolume_t, nActiveStepDecrement, FDiscVisVolume, nActiveStepDecrement );
SAME_IN_32_BIT( FVisVolume_t, anTotalTrackerCount, FDiscVisVolume, anMemoryLists );
SAME_IN_32_BIT( FVisVolume_t, paPortalIndices, FDiscVisVolume, nPortalIndicesOffset );
SAME_IN_32_BIT( FVisVolume_t, pWorldGeo, FDiscVisVolume, nMesh );
SAME_IN_32_BIT( FVisVolume_t, pUserData, FDiscVisVolume, nMemoryUserData );
SAME_SIZE_IN_32_BIT( FVisVolume_t, FDiscVisVolume );

SAME( FVisPlane_t, vPoint, FDiscVisPlane, afPoint );
SAME_SIZE( FVisPlane_t, FDiscVisPlane );

SAME_IN_32_BIT( FVisCell_t, nParentVolumeIdx, FDiscVisCell, nVolume );
SAME_IN_32_BIT( FVisCell_t, nPlaneCount, FDiscVisCell, nPlanes );
SAME_IN_32_BIT( FVisCell_t, paBoundingPlanes, FDiscVisCell, nPlanesOffset );
SAME_SIZE_IN_32_BIT( FVisCell_t, FDiscVisCell );

// The fields of the lights are checked in fmeshload.cpp.
SAME_SIZE( FLightInit_t, FDiscMeshLight );

static_assert( (int)FWORLD_SHAPETYPE_POINT == FDISC_SHAPE_POINT, "fdisc_world.h is wrong" );
static_assert( (int)FWORLD_SHAPETYPE_LINE == FDISC_SHAPE_LINE, "fdisc_world.h is wrong" );
static_assert( (int)FWORLD_SHAPETYPE_SPLINE == FDISC_SHAPE_SPLINE, "fdisc_world.h is wrong" );
static_assert( (int)FWORLD_SHAPETYPE_BOX == FDISC_SHAPE_BOX, "fdisc_world.h is wrong" );
static_assert( (int)FWORLD_SHAPETYPE_SPHERE == FDISC_SHAPE_SPHERE, "fdisc_world.h is wrong" );
static_assert( (int)FWORLD_SHAPETYPE_CYLINDER == FDISC_SHAPE_CYLINDER, "fdisc_world.h is wrong" );
static_assert( (int)FWORLD_SHAPETYPE_MESH == FDISC_SHAPE_MESH, "fdisc_world.h is wrong" );
static_assert( (int)FWORLD_SHAPETYPE_COUNT == FDISC_SHAPE_TYPE_COUNT, "fdisc_world.h is wrong" );
static_assert( FWORLD_MAX_MESH_SHAPE_LIGHTMAPS == FDISC_SHAPE_MAX_LIGHTMAPS, "fdisc_world.h is wrong" );

SAME_IN_32_BIT( CFWorldShapeInit, m_pShape, FDiscShape, nShapeOffset );
SAME_IN_32_BIT( CFWorldShapeInit, m_Mtx43, FDiscShape, afOrientation );
SAME_IN_32_BIT( CFWorldShapeInit, m_nParentShapeIndex, FDiscShape, nParent );
SAME_IN_32_BIT( CFWorldShapeInit, m_pGameData, FDiscShape, nGameDataOffset );
SAME_SIZE_IN_32_BIT( CFWorldShapeInit, FDiscShape );

SAME_SIZE( CFWorldShapeLine, FDiscShapeLine );
SAME( CFWorldShapeBox, m_fDimZ, FDiscShapeBox, afSize[2] );
SAME_SIZE( CFWorldShapeBox, FDiscShapeBox );
SAME_SIZE( CFWorldShapeSphere, FDiscShapeSphere );
SAME( CFWorldShapeCylinder, m_fDimY, FDiscShapeCylinder, fLength );
SAME_SIZE( CFWorldShapeCylinder, FDiscShapeCylinder );

SAME_IN_32_BIT( CFWorldShapeSpline, m_bClosedSpline, FDiscShapeSpline, nClosed );
SAME_IN_32_BIT( CFWorldShapeSpline, m_pPtArray, FDiscShapeSpline, nPointsOffset );
SAME_SIZE_IN_32_BIT( CFWorldShapeSpline, FDiscShapeSpline );

SAME_IN_32_BIT( CFWorldShapeMesh, m_papszLightMapName, FDiscShapeMesh, anLightmapNameOffset );
SAME_IN_32_BIT( CFWorldShapeMesh, m_anLightMapMotif, FDiscShapeMesh, anLightmapMotif );
SAME_IN_32_BIT( CFWorldShapeMesh, m_nMeshInstFlags, FDiscShapeMesh, nFlags );
SAME_IN_32_BIT( CFWorldShapeMesh, m_fCullDist2, FDiscShapeMesh, fCullDistanceSquared );
SAME_IN_32_BIT( CFWorldShapeMesh, m_TintRGB, FDiscShapeMesh, afTintRgb );
SAME_IN_32_BIT( CFWorldShapeMesh, m_nColorStreamCount, FDiscShapeMesh, nColorStreams );
SAME_IN_32_BIT( CFWorldShapeMesh, m_paColorStreams, FDiscShapeMesh, nColorStreamsOffset );
SAME_SIZE_IN_32_BIT( CFWorldShapeMesh, FDiscShapeMesh );

SAME_IN_32_BIT( ColorStream_t, nColorCount, FDiscColorStream, nColors );
SAME_IN_32_BIT( ColorStream_t, paVertexColors, FDiscColorStream, nColorsOffset );
SAME_SIZE_IN_32_BIT( ColorStream_t, FDiscColorStream );


namespace {

// For what is the same in memory as in the file.
template< class T, class DiscT >
void Copy( T *pTo, const DiscT *pFrom, u32 nCount = 1 ) {
	static_assert( sizeof( T ) == sizeof( DiscT ), "not the same as in the file" );
	if( nCount ) {
		std::memcpy( (void *)pTo, pFrom, sizeof( T ) * nCount );
	}
}


//////////////////////////////////////////////////////////////////////////////////////
// Visibility:
//////////////////////////////////////////////////////////////////////////////////////

// An array in resource memory, filled with 0. *ppArray is NULL if nCount is 0.
template< class T >
BOOL AllocRes( T **ppArray, u32 nCount ) {
	*ppArray = nCount ? (T *)fres_AlignedAllocAndZero( sizeof( T ) * nCount, alignof( T ) ) : NULL;
	return nCount == 0 || *ppArray;
}

void BuildVolumes( FVisVolume_t *pVolumes, u16 *pNextIndex, const FDiscView &Block, const FDiscVis &Disc ) {
	for( u32 i = 0; i < Disc.pHeader->nVolumes; i++ ) {
		const FDiscVisVolume &From = Disc.pVolumes[i];
		FVisVolume_t &To = pVolumes[i];

		To.nVolumeID = From.nId;
		To.nFlags = From.nFlags;
		Copy( &To.Key, &From.anVisitedKey );
		Copy( &To.spBoundingWS, &From.Bounds );
		To.nPortalCount = From.nPortals;
		To.nCellCount = From.nCells;
		To.nCellFirstIdx = From.nFirstCell;
		To.nActiveAdjacentSteps = From.nActiveSteps;
		To.nActiveStepDecrement = From.nActiveStepDecrement;
		To.pWorldGeo = (CFMeshInst *)(uintptr_t)From.nMesh;	// FDISC_VIS_NO_MESH becomes FVIS_INVALID_GEO_ID

		if( From.nPortals ) {
			To.paPortalIndices = pNextIndex;
			Copy( pNextIndex, Block.GetArray<uint16_t>( From.nPortalIndicesOffset, From.nPortals ), From.nPortals );
			pNextIndex += From.nPortals;
		}
	}
}

void BuildCells( FVisCell_t *pCells, FVisPlane_t *pNextPlane, const FDiscView &Block, const FDiscVis &Disc ) {
	for( u32 i = 0; i < Disc.pHeader->nCells; i++ ) {
		const FDiscVisCell &From = Disc.pCells[i];
		FVisCell_t &To = pCells[i];

		Copy( &To.spBoundingWS, &From.Bounds );
		To.nParentVolumeIdx = From.nVolume;
		To.nPlaneCount = From.nPlanes;

		if( From.nPlanes ) {
			To.paBoundingPlanes = pNextPlane;
			Copy( pNextPlane, Block.GetArray<FDiscVisPlane>( From.nPlanesOffset, From.nPlanes ), From.nPlanes );
			pNextPlane += From.nPlanes;
		}
	}
}


//////////////////////////////////////////////////////////////////////////////////////
// Objects:
//////////////////////////////////////////////////////////////////////////////////////

// Like AllocRes, but in frame memory.
template< class T >
BOOL AllocFrame( T **ppArray, u32 nCount ) {
	*ppArray = nCount ? (T *)fmem_AllocAndZero( sizeof( T ) * nCount, alignof( T ) ) : NULL;
	return nCount == 0 || *ppArray;
}

// Makes the engine's shapes. Everything they point at stays in the file, apart from structs
// that have pointers themselves.
class ShapeBuilder {
public:
	ShapeBuilder( u8 *pData, const FDiscShapes &Disc ) : m_pData( pData ), m_Disc( Disc ) {}

	CFWorldShapeInit *Build() {
		CFWorldShapeInit *pShapes;
		if( !AllocFrame( &pShapes, m_Disc.nShapes ) || !AllocFrame( &m_pNextSpline, m_Disc.nSplines ) ||
			!AllocFrame( &m_pNextMesh, m_Disc.nMeshes ) || !AllocFrame( &m_pNextStream, m_Disc.nColorStreams ) ) {
			return NULL;
		}

		for( u32 i = 0; i < m_Disc.nShapes; i++ ) {
			const FDiscShape &From = m_Disc.pShapes[i];
			CFWorldShapeInit &To = pShapes[i];

			To.m_nShapeType = (FWorldShapeType_e)From.nType;
			To.m_pShape = BuildShape( From );
			Copy( &To.m_Mtx43, &From.afOrientation );
			To.m_nParentShapeIndex = From.nParent;
			To.m_pGameData = At<void>( From.nGameDataOffset );
		}

		return pShapes;
	}

private:
	u8 *m_pData;
	const FDiscShapes &m_Disc;
	CFWorldShapeSpline *m_pNextSpline = nullptr;
	CFWorldShapeMesh *m_pNextMesh = nullptr;
	ColorStream_t *m_pNextStream = nullptr;

	// What's at nOffset in the file, or NULL for an offset of 0.
	template< class T >
	T *At( u32 nOffset ) {
		return nOffset ? (T *)( m_pData + nOffset ) : nullptr;
	}

	void *BuildShape( const FDiscShape &From ) {
		switch( From.nType ) {
			case FDISC_SHAPE_POINT:		return NULL;
			case FDISC_SHAPE_SPLINE:	return BuildSpline( *At<FDiscShapeSpline>( From.nShapeOffset ) );
			case FDISC_SHAPE_MESH:		return BuildMesh( *At<FDiscShapeMesh>( From.nShapeOffset ) );
			default:					return At<void>( From.nShapeOffset );
		}
	}

	CFWorldShapeSpline *BuildSpline( const FDiscShapeSpline &From ) {
		CFWorldShapeSpline *pTo = m_pNextSpline++;
		pTo->m_nPointCount = From.nPoints;
		pTo->m_bClosedSpline = From.nClosed;
		pTo->m_pPtArray = At<CFVec3>( From.nPointsOffset );
		return pTo;
	}

	CFWorldShapeMesh *BuildMesh( const FDiscShapeMesh &From ) {
		CFWorldShapeMesh *pTo = m_pNextMesh++;
		pTo->m_pszMeshName = At<char>( From.nNameOffset );
		for( u32 i = 0; i < FDISC_SHAPE_MAX_LIGHTMAPS; i++ ) {
			pTo->m_papszLightMapName[i] = At<char>( From.anLightmapNameOffset[i] );
			pTo->m_anLightMapMotif[i] = From.anLightmapMotif[i];
		}
		pTo->m_nMeshInstFlags = From.nFlags;
		pTo->m_fCullDist2 = From.fCullDistanceSquared;
		Copy( &pTo->m_TintRGB, &From.afTintRgb );
		pTo->m_nColorStreamCount = From.nColorStreams;

		if( From.nColorStreams ) {
			const auto *pStreams = At<FDiscColorStream>( From.nColorStreamsOffset );
			pTo->m_paColorStreams = m_pNextStream;
			for( u32 i = 0; i < From.nColorStreams; i++, m_pNextStream++ ) {
				m_pNextStream->nVBIndex = pStreams[i].nVertexBuffer;
				m_pNextStream->nColorCount = pStreams[i].nColors;
				m_pNextStream->paVertexColors = At<void>( pStreams[i].nColorsOffset );
			}
		}

		return pTo;
	}
};

}


FVisData_t *fworldload_BuildVis( const FDiscView &Block, u32 nMeshes, cchar *pszResName ) {
	FDiscVis Disc;
	if( !fdisc_ReadVis( Block, nMeshes, Disc ) ) {
		DEVPRINTF( "fworldload_BuildVis(): The visibility data of '%s' is damaged.\n", pszResName );
		return NULL;
	}

	const FDiscVisHeader &Header = *Disc.pHeader;
	const FResFrame_t Frame = fres_GetFrame();

	FVisData_t *pVis;
	u16 *pPortalIndices;
	FVisPlane_t *pPlanes;
	if( !AllocRes( &pVis, 1 ) || !AllocRes( &pVis->CellTree.paNodes, Header.nNodes ) ||
		!AllocRes( &pVis->paPortals, Header.nPortals ) || !AllocRes( &pVis->paVolumes, Header.nVolumes ) ||
		!AllocRes( &pVis->paCells, Header.nCells ) || !AllocRes( &pVis->paLights, Header.nLights ) ||
		!AllocRes( &pPortalIndices, Disc.nPortalIndices ) || !AllocRes( &pPlanes, Disc.nPlanes ) ) {
		DEVPRINTF( "fworldload_BuildVis(): Not enough memory for '%s'.\n", pszResName );
		fres_ReleaseFrame( Frame );
		return NULL;
	}

	pVis->nPortalCount = Header.nPortals;
	pVis->nCellCount = Header.nCells;
	pVis->nVolumeCount = Header.nVolumes;
	pVis->nLightCount = Header.nLights;
	pVis->CellTree.nFirstNodeIndex = Header.nRootNode;
	pVis->CellTree.nNodeCount = Header.nNodes;
	Copy( &pVis->AmbientLightColor, &Header.afAmbientRgb );
	pVis->fAmbientLightIntensity = Header.fAmbientIntensity;
	pVis->fFogStartZ = Header.fFogStart;
	pVis->fFogEndZ = Header.fFogEnd;
	Copy( &pVis->FogMotif, &Header.FogMotif );

	Copy( pVis->CellTree.paNodes, Disc.pNodes, Header.nNodes );
	Copy( pVis->paPortals, Disc.pPortals, Header.nPortals );
	BuildVolumes( pVis->paVolumes, pPortalIndices, Block, Disc );
	BuildCells( pVis->paCells, pPlanes, Block, Disc );
	Copy( pVis->paLights, Disc.pLights, Header.nLights );

	return pVis;
}


BOOL fworldload_BuildShapes( void *pBlock, u32 nBytes, cchar *pszResName, CFWorldShapeInit **ppShapes, u32 *pnShapes ) {
	FDiscShapes Disc{ FDiscView( nullptr, 0 ) };
	if( !fdisc_ReadShapes( FDiscView( pBlock, nBytes ), Disc ) ) {
		DEVPRINTF( "fworldload_BuildShapes(): The objects of '%s' are damaged.\n", pszResName );
		return FALSE;
	}

	const FMemFrame_t Frame = fmem_GetFrame();
	*ppShapes = ShapeBuilder( (u8 *)pBlock + sizeof( FDiscShapesHeader ), Disc ).Build();
	*pnShapes = Disc.nShapes;

	if( Disc.nShapes && !*ppShapes ) {
		DEVPRINTF( "fworldload_BuildShapes(): Not enough memory for '%s'.\n", pszResName );
		fmem_ReleaseFrame( Frame );
		return FALSE;
	}

	return TRUE;
}
