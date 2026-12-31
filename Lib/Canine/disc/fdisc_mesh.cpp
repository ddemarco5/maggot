//////////////////////////////////////////////////////////////////////////////////////
// fdisc_mesh.cpp - Canine description of a mesh (.ape) as it is on the disc.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdisc_mesh.h"

#include <algorithm>
#include <cstring>
#include <span>


namespace {

template< size_t nSize >
bool IsText( const char (&szText)[nSize] ) {
	return std::memchr( szText, 0, nSize ) != nullptr;
}

class MeshReader {
public:
	MeshReader( const FDiscView &File, FDiscMesh &Mesh ) : m_File( File ), m_Mesh( Mesh ) {}

	bool Read() {
		return ReadHeader() && CheckBones() && CheckSegments() && CheckLights() &&
			   CheckVertexBuffers() && CheckIndexBuffers() && CheckMaterials() && CheckTrees();
	}

private:
	const FDiscView &m_File;
	FDiscMesh &m_Mesh;
	uint64_t m_nBytesFound = 0;

	// Finds an array. No two of them share bytes in a good file, so if they add up to more
	// than the file, it's damaged. Without this, a few bad offsets could make a small file
	// look enormous.
	template< class T >
	bool Find( uint32_t nOffset, size_t nCount, const T **ppArray ) {
		*ppArray = nullptr;
		if( nCount == 0 ) {
			return true;
		}

		const T *pArray = m_File.GetArray<T>( nOffset, nCount );
		if( nOffset == 0 || !pArray ) {
			return false;
		}

		m_nBytesFound += (uint64_t)nCount * sizeof( T );
		*ppArray = pArray;
		return m_nBytesFound <= m_File.GetBytes();
	}

	bool IsBone( uint8_t nBone ) const {
		return nBone < m_Mesh.pHeader->nBones;
	}

	bool IsBoneOrNone( uint8_t nBone ) const {
		return nBone == FDISC_MESH_NONE || IsBone( nBone );
	}

	bool ReadHeader() {
		const auto *pHeader = m_File.Get<FDiscMeshHeader>( 0 );
		m_Mesh.pHeader = pHeader;

		return pHeader && IsText( pHeader->szName ) && pHeader->nLods <= FDISC_MESH_MAX_LODS &&
			   pHeader->nMovingBones <= pHeader->nBones && IsBoneOrNone( pHeader->nRootBone ) &&
			   Find( pHeader->nSegmentsOffset, pHeader->nSegments, &m_Mesh.pSegments ) &&
			   Find( pHeader->nBonesOffset, pHeader->nBones, &m_Mesh.pBones ) &&
			   Find( pHeader->nLightsOffset, pHeader->nLights, &m_Mesh.pLights ) &&
			   Find( pHeader->nMaterialsOffset, pHeader->nMaterials, &m_Mesh.pMaterials ) &&
			   Find( pHeader->nTexLayersOffset, pHeader->nTexLayers, &m_Mesh.pTexLayers ) &&
			   Find( pHeader->nTreesOffset, pHeader->nTrees, &m_Mesh.pTrees ) &&
			   Find( pHeader->nBufferInfoOffset, 1, &m_Mesh.pBufferInfo );
	}

	bool CheckBones() {
		// The length of the list of children isn't stored anywhere.
		for( const FDiscMeshBone &Bone : std::span( m_Mesh.pBones, m_Mesh.pHeader->nBones ) ) {
			if( !IsText( Bone.szName ) || !IsBoneOrNone( Bone.nParent ) ) {
				return false;
			}
			if( Bone.nChildren ) {
				m_Mesh.nChildBones = std::max<uint32_t>( m_Mesh.nChildBones, Bone.nFirstChild + Bone.nChildren );
			}
		}

		return Find( m_Mesh.pHeader->nChildBonesOffset, m_Mesh.nChildBones, &m_Mesh.pChildBones ) &&
			   std::ranges::all_of( std::span( m_Mesh.pChildBones, m_Mesh.nChildBones ), [&]( uint8_t nBone ) {
				   return IsBone( nBone );
			   } );
	}

	bool CheckSegments() {
		return std::ranges::all_of( std::span( m_Mesh.pSegments, m_Mesh.pHeader->nSegments ), [&]( const FDiscMeshSegment &Segment ) {
			return Segment.nBones <= std::size( Segment.anBone ) &&
				   std::all_of( Segment.anBone, Segment.anBone + Segment.nBones, [&]( uint8_t nBone ) { return IsBone( nBone ); } );
		} );
	}

	bool CheckLights() {
		return std::ranges::all_of( std::span( m_Mesh.pLights, m_Mesh.pHeader->nLights ), [&]( const FDiscMeshLight &Light ) {
			return IsText( Light.szName ) && IsText( Light.szProjectedTexture ) && IsText( Light.szCoronaTexture ) &&
				   IsBoneOrNone( Light.nBone );
		} );
	}

	bool CheckVertexBuffers() {
		if( !Find( m_Mesh.pBufferInfo->nVertexBuffersOffset, m_Mesh.pBufferInfo->nVertexBuffers, &m_Mesh.pVertexBuffers ) ) {
			return false;
		}

		for( const FDiscMeshVertexBuffer &Buffer : std::span( m_Mesh.pVertexBuffers, m_Mesh.pBufferInfo->nVertexBuffers ) ) {
			// Checked first, because the sizes below are products of them.
			if( Buffer.nVertices == 0 || Buffer.nVertices > m_File.GetBytes() || Buffer.nVertexBytes < 3 * sizeof( float ) ) {
				return false;
			}

			const uint64_t nVertexBytes = (uint64_t)Buffer.nVertices * Buffer.nVertexBytes;
			const uint64_t nUvBytes = (uint64_t)Buffer.nVertices * Buffer.nLightmapUvs * 2 * sizeof( float );
			const uint64_t nTangentBytes = (uint64_t)Buffer.nVertices * 6 * sizeof( float );
			if( std::max( { nVertexBytes, nUvBytes, nTangentBytes } ) > SIZE_MAX ) {
				return false;
			}

			const float *pfUnused;
			if( Buffer.nVertexBytes % sizeof( float ) ||
				!Find( Buffer.nVerticesOffset, size_t( nVertexBytes / sizeof( float ) ), &pfUnused ) ) {
				return false;
			}
			if( Buffer.nLightmapUvsOffset &&
				( nUvBytes == 0 || !Find( Buffer.nLightmapUvsOffset, size_t( nUvBytes / sizeof( float ) ), &pfUnused ) ) ) {
				return false;
			}
			if( Buffer.nTangentsOffset && !Find( Buffer.nTangentsOffset, size_t( nTangentBytes / sizeof( float ) ), &pfUnused ) ) {
				return false;
			}
		}

		return true;
	}

	bool CheckIndexBuffers() {
		const FDiscMeshBufferInfo &Info = *m_Mesh.pBufferInfo;
		if( !Find( Info.nIndexCountsOffset, Info.nIndexBuffers, &m_Mesh.pIndexCounts ) ||
			!Find( Info.nIndexBuffersOffset, Info.nIndexBuffers, &m_Mesh.pIndexBufferOffsets ) ) {
			return false;
		}

		for( uint32_t i = 0; i < Info.nIndexBuffers; i++ ) {
			const uint16_t *pUnused;
			if( !Find( m_Mesh.pIndexBufferOffsets[i], m_Mesh.pIndexCounts[i], &pUnused ) ) {
				return false;
			}
		}

		return true;
	}

	// The part of the cluster's index buffer from nFirst on. Its indices have to be among the
	// nVertices from nMinVertex on, and those have to be in the cluster's vertex buffer.
	bool AreIndicesGood( const FDiscMeshCluster &Cluster, uint32_t nFirst, uint32_t nCount, uint32_t nMinVertex, uint32_t nVertices ) const {
		if( nFirst + nCount > m_Mesh.pIndexCounts[Cluster.nIndexBuffer] ||
			nMinVertex + nVertices > m_Mesh.pVertexBuffers[Cluster.nVertexBuffer].nVertices ) {
			return false;
		}

		const auto *pIndices = m_File.GetArray<uint16_t>( m_Mesh.pIndexBufferOffsets[Cluster.nIndexBuffer] + nFirst * sizeof( uint16_t ), nCount );
		return pIndices && std::ranges::all_of( std::span( pIndices, nCount ), [&]( uint16_t nVertex ) {
			return nVertex >= nMinVertex && nVertex < nMinVertex + nVertices;
		} );
	}

	bool CheckCluster( const FDiscMeshCluster &Cluster ) {
		if( Cluster.nSegment >= m_Mesh.pHeader->nSegments || Cluster.nVertexBuffer >= m_Mesh.pBufferInfo->nVertexBuffers ||
			Cluster.nIndexBuffer >= m_Mesh.pBufferInfo->nIndexBuffers ) {
			return false;
		}

		const FDiscMeshTriangles &Triangles = Cluster.Triangles;
		if( Triangles.nTriangles &&
			!AreIndicesGood( Cluster, Triangles.nFirstIndex, Triangles.nTriangles * 3, Triangles.nMinVertex, Triangles.nVertices ) ) {
			return false;
		}

		const FDiscMeshStrip *pStrips;
		if( !Find( Cluster.nStripsOffset, Cluster.nStrips, &pStrips ) ) {
			return false;
		}
		m_Mesh.nStrips += Cluster.nStrips;

		return std::ranges::all_of( std::span( pStrips, Cluster.nStrips ), [&]( const FDiscMeshStrip &Strip ) {
			return AreIndicesGood( Cluster, Strip.nFirstIndex, Strip.nTriangles + 2, Strip.nMinVertex, Strip.nVertices );
		} );
	}

	bool CheckMaterials() {
		for( const FDiscMeshMaterial &Material : std::span( m_Mesh.pMaterials, m_Mesh.pHeader->nMaterials ) ) {
			const bool bLayersGood = std::ranges::all_of( Material.anTexLayer, [&]( uint8_t nLayer ) {
				return nLayer == FDISC_MESH_NONE || nLayer < m_Mesh.pHeader->nTexLayers;
			} );
			if( !bLayersGood ) {
				return false;
			}

			// In other materials nFacingBone can be anything.
			if( ( Material.nFlags & ( FDISC_MESH_ANGULAR_GLOW | FDISC_MESH_ANGULAR_ALPHA ) ) && m_Mesh.pHeader->nMovingBones &&
				!IsBoneOrNone( Material.nFacingBone ) ) {
				return false;
			}

			const FDiscMeshDrawInfo *pInfo;
			const FDiscMeshCluster *pClusters;
			if( !Find( Material.nDrawInfoOffset, 1, &pInfo ) || !Find( pInfo->nClustersOffset, pInfo->nClusters, &pClusters ) ) {
				return false;
			}
			m_Mesh.nClusters += pInfo->nClusters;

			if( !std::ranges::all_of( std::span( pClusters, pInfo->nClusters ), [&]( const FDiscMeshCluster &Cluster ) {
					return CheckCluster( Cluster );
				} ) ) {
				return false;
			}
		}

		return true;
	}

	bool CheckLeaf( const FDiscMeshNode &Leaf ) {
		const uint32_t nTriangles = Leaf.nTrianglesOrChild;
		const uint32_t nTriangleBytes = fdisc_GetMeshTriangleBytes( nTriangles );
		const FDiscMeshPacket *pPackets;
		const float *pfUnused;
		if( Leaf.nPackets == 0 || nTriangles == 0 || !Find( Leaf.nPacketsOffset, Leaf.nPackets, &pPackets ) ||
			!Find( Leaf.nTrianglesOffset, nTriangleBytes / sizeof( float ), &pfUnused ) ) {
			return false;
		}
		m_Mesh.nPackets += Leaf.nPackets;
		m_Mesh.nTriangleBytes += nTriangleBytes;

		const auto *pIndices = m_File.GetArray<uint16_t>( Leaf.nTrianglesOffset, nTriangles * 3 );
		uint32_t nUsed = 0;
		for( const FDiscMeshPacket &Packet : std::span( pPackets, Leaf.nPackets ) ) {
			nUsed += Packet.nTriangles;
			if( Packet.nVertexBuffer >= m_Mesh.pBufferInfo->nVertexBuffers || nUsed > nTriangles ||
				Packet.nFirstIndex + Packet.nTriangles * 3u > nTriangles * 3 ) {
				return false;
			}

			const uint32_t nVertices = m_Mesh.pVertexBuffers[Packet.nVertexBuffer].nVertices;
			if( !std::ranges::all_of( std::span( pIndices + Packet.nFirstIndex, Packet.nTriangles * 3 ), [&]( uint16_t nVertex ) {
					return nVertex < nVertices;
				} ) ) {
				return false;
			}
		}

		return true;
	}

	// Follows the tree from pNodes[nNode] down. nVisits stops it if nodes are used again.
	bool CheckNode( const FDiscMeshTree &Tree, const FDiscMeshNode *pNodes, uint32_t nNode, uint32_t nDepth, uint32_t &nVisits ) {
		const FDiscMeshNode &Node = pNodes[nNode];
		const uint32_t nAxes = fdisc_GetMeshHullAxes( Tree.nHullType );
		if( ++nVisits > Tree.nNodes || nDepth > FDISC_MESH_MAX_TREE_DEPTH || Node.nFirstRange + nAxes > Tree.nNodes * nAxes ) {
			return false;
		}

		if( Node.nPacketsOffset ) {
			return CheckLeaf( Node );
		}

		const uint32_t nChild = Node.nTrianglesOrChild;
		return nChild > nNode && nChild + 1 < Tree.nNodes &&
			   CheckNode( Tree, pNodes, nChild, nDepth + 1, nVisits ) &&
			   CheckNode( Tree, pNodes, nChild + 1, nDepth + 1, nVisits );
	}

	bool CheckTrees() {
		for( const FDiscMeshTree &Tree : std::span( m_Mesh.pTrees, m_Mesh.pHeader->nTrees ) ) {
			const uint32_t nAxes = fdisc_GetMeshHullAxes( Tree.nHullType );
			const FDiscMeshNode *pNodes;
			const FDiscMeshRange *pRanges;
			const float *pfUnused;
			if( Tree.nSegment >= m_Mesh.pHeader->nSegments || nAxes == 0 || fdisc_GetMeshHullAxes( Tree.nRootHullType ) == 0 ||
				Tree.nNodes == 0 || Tree.nRootPoints > FDISC_MESH_MAX_ROOT_POINTS ||
				!Find( Tree.nNodesOffset, Tree.nNodes, &pNodes ) ||
				!Find( Tree.nRangesOffset, Tree.nNodes * nAxes, &pRanges ) ||
				!Find( Tree.nRootPointsOffset, Tree.nRootPoints * 3, &pfUnused ) ) {
				return false;
			}
			m_Mesh.nNodes += Tree.nNodes;
			m_Mesh.nRanges += Tree.nNodes * nAxes;
			m_Mesh.nRootPoints += Tree.nRootPoints;

			// All nodes have to be part of the tree, so that all of them get checked.
			uint32_t nVisits = 0;
			if( !CheckNode( Tree, pNodes, 0, 1, nVisits ) || nVisits != Tree.nNodes ) {
				return false;
			}
		}

		return true;
	}
};

}	// namespace


bool fdisc_ReadMesh( const FDiscView &File, FDiscMesh *pMesh ) {
	*pMesh = {};
	return MeshReader( File, *pMesh ).Read();
}
