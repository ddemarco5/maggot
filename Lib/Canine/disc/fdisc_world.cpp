//////////////////////////////////////////////////////////////////////////////////////
// fdisc_world.cpp - Canine description of a level (.wld) as it is on the disc.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdisc_world.h"

#include <algorithm>
#include <cstring>
#include <span>

#include "fdisc_gamedata.h"


namespace {

// Whether there's a text at nOffset that ends inside the data, or none at all.
bool IsTextOrNone( const FDiscView &Data, uint32_t nOffset ) {
	if( nOffset == 0 ) {
		return true;
	}

	const auto *pszText = Data.Get<char>( nOffset );
	return pszText && std::memchr( pszText, 0, Data.GetBytes() - nOffset );
}


class VisReader {
public:
	VisReader( const FDiscView &Block, uint32_t nMeshes, FDiscVis &Vis ) : m_Block( Block ), m_nMeshes( nMeshes ), m_Vis( Vis ) {}

	bool Read() {
		return ReadHeader() && CheckNodes() && CheckPortals() && CheckVolumes() && CheckCells() && CheckLights();
	}

private:
	const FDiscView &m_Block;
	uint32_t m_nMeshes;
	FDiscVis &m_Vis;
	uint64_t m_nBytesFound = 0;

	// Finds an array. No two of them share bytes in a good file, so if they add up to more
	// than the block, it's damaged.
	template< class T >
	bool Find( uint32_t nOffset, size_t nCount, const T **ppArray ) {
		*ppArray = nCount ? m_Block.GetArray<T>( nOffset, nCount ) : nullptr;
		m_nBytesFound += (uint64_t)nCount * sizeof( T );
		return nCount == 0 || ( nOffset != 0 && *ppArray && m_nBytesFound <= m_Block.GetBytes() );
	}

	bool ReadHeader() {
		m_Vis.pHeader = m_Block.Get<FDiscVisHeader>( 0 );
		if( !m_Vis.pHeader ) {
			return false;
		}

		const FDiscVisHeader &Header = *m_Vis.pHeader;
		return Header.nPortals <= FDISC_VIS_MAX_PORTALS && Header.nVolumes <= FDISC_VIS_MAX_VOLUMES &&
			   Header.nVolumes > 0 && Header.nRootNode < Header.nNodes &&
			   Find( Header.nNodesOffset, Header.nNodes, &m_Vis.pNodes ) &&
			   Find( Header.nPortalsOffset, Header.nPortals, &m_Vis.pPortals ) &&
			   Find( Header.nVolumesOffset, Header.nVolumes, &m_Vis.pVolumes ) &&
			   Find( Header.nCellsOffset, Header.nCells, &m_Vis.pCells ) &&
			   Find( Header.nLightsOffset, Header.nLights, &m_Vis.pLights );
	}

	// Every child has to come after its parent, and know that it's the parent. So there can't
	// be a loop, and each node is used once.
	bool CheckNodes() {
		const FDiscVisHeader &Header = *m_Vis.pHeader;
		for( uint32_t i = 0; i < Header.nNodes; i++ ) {
			const FDiscVisNode &Node = m_Vis.pNodes[i];
			for( const uint16_t nChild : Node.anChild ) {
				if( nChild != FDISC_VIS_NONE && ( nChild <= i || nChild >= Header.nNodes || m_Vis.pNodes[nChild].nParent != i ) ) {
					return false;
				}
			}

			if( ( Node.nCell != FDISC_VIS_NONE && Node.nCell >= Header.nCells ) ||
				( Node.nParent != FDISC_VIS_NONE && Node.nParent >= i ) ) {
				return false;
			}

			uint32_t nDepth = 1;
			for( uint32_t n = Node.nParent; n != FDISC_VIS_NONE; n = m_Vis.pNodes[n].nParent ) {
				if( ++nDepth > FDISC_VIS_MAX_TREE_DEPTH ) {
					return false;
				}
			}
		}

		return true;
	}

	bool CheckPortals() {
		for( uint32_t i = 0; i < m_Vis.pHeader->nPortals; i++ ) {
			const FDiscVisPortal &Portal = m_Vis.pPortals[i];
			if( Portal.nId != i || Portal.nCorners > FDISC_VIS_MAX_PORTAL_CORNERS || !IsInVolume( Portal, 0 ) ) {
				return false;
			}

			const bool bOneSided = ( Portal.nFlags & FDISC_VIS_PORTAL_BLOCKS_VIEW ) && Portal.anVolume[1] == FDISC_VIS_NONE;
			if( !bOneSided && !IsInVolume( Portal, 1 ) ) {
				return false;
			}
		}

		return true;
	}

	bool IsInVolume( const FDiscVisPortal &Portal, uint32_t nSide ) const {
		const uint32_t nVolume = Portal.anVolume[nSide];
		return nVolume < m_Vis.pHeader->nVolumes && Portal.anIndexInVolume[nSide] < m_Vis.pVolumes[nVolume].nPortals;
	}

	bool CheckVolumes() {
		const FDiscVisHeader &Header = *m_Vis.pHeader;
		for( uint32_t i = 0; i < Header.nVolumes; i++ ) {
			const FDiscVisVolume &Volume = m_Vis.pVolumes[i];
			if( Volume.nId != i || (uint32_t)Volume.nFirstCell + Volume.nCells > Header.nCells ||
				( Volume.nMesh != FDISC_VIS_NO_MESH && Volume.nMesh >= m_nMeshes ) ) {
				return false;
			}

			const uint16_t *pIndices;
			if( !Find( Volume.nPortalIndicesOffset, Volume.nPortals, &pIndices ) ||
				!std::ranges::all_of( std::span( pIndices, Volume.nPortals ), [&]( uint16_t n ) { return n < Header.nPortals; } ) ) {
				return false;
			}
			m_Vis.nPortalIndices += Volume.nPortals;
		}

		return true;
	}

	bool CheckCells() {
		for( const FDiscVisCell &Cell : std::span( m_Vis.pCells, m_Vis.pHeader->nCells ) ) {
			const FDiscVisPlane *pPlanes;
			if( Cell.nVolume >= m_Vis.pHeader->nVolumes || !Find( Cell.nPlanesOffset, Cell.nPlanes, &pPlanes ) ) {
				return false;
			}
			m_Vis.nPlanes += Cell.nPlanes;
		}

		return true;
	}

	bool CheckLights() {
		return std::ranges::all_of( std::span( m_Vis.pLights, m_Vis.pHeader->nLights ), []( const FDiscMeshLight &Light ) {
			return std::memchr( Light.szName, 0, sizeof( Light.szName ) ) &&
				   std::memchr( Light.szProjectedTexture, 0, sizeof( Light.szProjectedTexture ) ) &&
				   std::memchr( Light.szCoronaTexture, 0, sizeof( Light.szCoronaTexture ) );
		} );
	}
};


bool CheckMesh( const FDiscView &Data, const FDiscShapeMesh &Mesh ) {
	if( !IsTextOrNone( Data, Mesh.nNameOffset ) ||
		!std::ranges::all_of( Mesh.anLightmapNameOffset, [&]( uint32_t nOffset ) { return IsTextOrNone( Data, nOffset ); } ) ) {
		return false;
	}

	if( Mesh.nColorStreams == 0 ) {
		return true;
	}

	const auto *pStreams = Data.GetArray<FDiscColorStream>( Mesh.nColorStreamsOffset, Mesh.nColorStreams );
	return Mesh.nColorStreamsOffset != 0 && pStreams &&
		   std::ranges::all_of( std::span( pStreams, Mesh.nColorStreams ), [&]( const FDiscColorStream &Stream ) {
			   return Stream.nColors == 0 || ( Stream.nColorsOffset != 0 && Data.GetArray<uint32_t>( Stream.nColorsOffset, Stream.nColors ) );
		   } );
}

bool CheckSpline( const FDiscView &Data, const FDiscShapeSpline &Spline ) {
	using Point = float[3];
	return Spline.nPoints == 0 || ( Spline.nPointsOffset != 0 && Data.GetArray<Point>( Spline.nPointsOffset, Spline.nPoints ) );
}

bool CheckShape( const FDiscShape &Shape, FDiscShapes &Shapes ) {
	const FDiscView &Data = Shapes.Data;

	if( Shape.nParent < -1 || ( Shape.nParent >= 0 && (uint32_t)Shape.nParent >= Shapes.nShapes ) ) {
		return false;
	}

	if( Shape.nGameDataOffset ) {
		const auto *pGameData = Data.Get<FDiscGameData>( Shape.nGameDataOffset );
		if( !pGameData || !Data.GetArray<uint8_t>( Shape.nGameDataOffset, pGameData->nBytes ) ) {
			return false;
		}
	}

	if( Shape.nType == FDISC_SHAPE_POINT ) {
		return true;
	}
	if( Shape.nShapeOffset == 0 ) {
		return false;
	}

	switch( Shape.nType ) {
		case FDISC_SHAPE_LINE:
			return Data.Get<FDiscShapeLine>( Shape.nShapeOffset ) != nullptr;

		case FDISC_SHAPE_SPLINE: {
			const auto *pSpline = Data.Get<FDiscShapeSpline>( Shape.nShapeOffset );
			Shapes.nSplines++;
			return pSpline && CheckSpline( Data, *pSpline );
		}

		case FDISC_SHAPE_BOX:
			return Data.Get<FDiscShapeBox>( Shape.nShapeOffset ) != nullptr;

		case FDISC_SHAPE_SPHERE:
			return Data.Get<FDiscShapeSphere>( Shape.nShapeOffset ) != nullptr;

		case FDISC_SHAPE_CYLINDER:
			return Data.Get<FDiscShapeCylinder>( Shape.nShapeOffset ) != nullptr;

		case FDISC_SHAPE_MESH: {
			const auto *pMesh = Data.Get<FDiscShapeMesh>( Shape.nShapeOffset );
			if( !pMesh || !CheckMesh( Data, *pMesh ) ) {
				return false;
			}
			Shapes.nMeshes++;
			Shapes.nColorStreams += pMesh->nColorStreams;
			return true;
		}
	}

	return false;
}

}


bool fdisc_ReadVis( const FDiscView &Block, uint32_t nMeshes, FDiscVis &Vis ) {
	Vis = {};
	return VisReader( Block, nMeshes, Vis ).Read();
}


bool fdisc_ReadShapes( const FDiscView &Block, FDiscShapes &Shapes ) {
	const auto *pHeader = Block.Get<FDiscShapesHeader>( 0 );
	if( !pHeader ) {
		return false;
	}

	const FDiscView Data( pHeader + 1, Block.GetBytes() - sizeof( FDiscShapesHeader ) );
	Shapes = { Data, Data.GetArray<FDiscShape>( 0, pHeader->nShapes ), pHeader->nShapes, 0, 0, 0 };

	return Shapes.pShapes && std::ranges::all_of( std::span( Shapes.pShapes, Shapes.nShapes ), [&]( const FDiscShape &Shape ) {
		return CheckShape( Shape, Shapes );
	} );
}
