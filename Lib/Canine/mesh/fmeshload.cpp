//////////////////////////////////////////////////////////////////////////////////////
// fmeshload.cpp - Canine loading of meshes: from the file to the structs of the engine.
//
// TODO: Port the rest of Lib/Fang2/dx/fdx8load.cpp to here, and then take that file out of
// the build. For now the work is split between the two. This file checks a mesh file and
// builds the FMesh_t and all that belongs to it. fdx8load.cpp calls it, and still
//	- counts the texture layers that scroll or flip
//	- loads the textures, through the shader registers, and makes the materials' hash keys
//	- creates the Direct3D vertex and index buffers, and the vertices for collisions
//	- releases all of that again
// That code is Fang2's, so it has to be written anew instead of copied.
//////////////////////////////////////////////////////////////////////////////////////

#include "fmeshload.h"

#include <cstddef>
#include <cstring>

#include "fdata.h"
#include "fheap.h"
#include "fmesh.h"
#include "fmesh_coll.h"
#include "fres.h"
#include "fsh.h"
#include "dx/fdx8mesh.h"
#include "dx/fdx8vb.h"


// Checks fdisc_mesh.h. Structs without pointers are the same in memory as in the file, and
// get copied. The others are only the same when pointers have 4 bytes.
#define SAME( Type, Field, DiscType, DiscField )	\
	static_assert( offsetof( Type, Field ) == offsetof( DiscType, DiscField ), "fdisc_mesh.h is wrong" )
#define SAME_SIZE( Type, DiscType )	\
	static_assert( sizeof(Type) == sizeof(DiscType), "fdisc_mesh.h is wrong" )
#define SAME_IN_32_BIT( Type, Field, DiscType, DiscField )	\
	static_assert( sizeof(void *) != 4 || offsetof( Type, Field ) == offsetof( DiscType, DiscField ), "fdisc_mesh.h is wrong" )
#define SAME_SIZE_IN_32_BIT( Type, DiscType )	\
	static_assert( sizeof(void *) != 4 || sizeof(Type) == sizeof(DiscType), "fdisc_mesh.h is wrong" )

SAME( CFSphere, m_fRadius, FDiscSphere, fRadius );
SAME( CFSphere, m_Pos, FDiscSphere, afCenter );
SAME_SIZE( CFSphere, FDiscSphere );
SAME( CFColorMotif, nMotifIndex, FDiscMotif, nMotif );
SAME_SIZE( CFColorMotif, FDiscMotif );

SAME( FMeshSeg_t, BoundSphere_MS, FDiscMeshSegment, Bounds );
SAME( FMeshSeg_t, nBoneMtxCount, FDiscMeshSegment, nBones );
SAME( FMeshSeg_t, anBoneMtxIndex, FDiscMeshSegment, anBone );
SAME_SIZE( FMeshSeg_t, FDiscMeshSegment );

SAME( FMeshBone_t, AtRestBoneToModelMtx, FDiscMeshBone, afBoneToModel );
SAME( FMeshBone_t, AtRestModelToBoneMtx, FDiscMeshBone, afModelToBone );
SAME( FMeshBone_t, AtRestParentToBoneMtx, FDiscMeshBone, afParentToBone );
SAME( FMeshBone_t, AtRestBoneToParentMtx, FDiscMeshBone, afBoneToParent );
SAME( FMeshBone_t, SegmentedBoundSphere_BS, FDiscMeshBone, Bounds );
SAME( FMeshBone_t, Skeleton.nParentBoneIndex, FDiscMeshBone, nParent );
SAME( FMeshBone_t, Skeleton.nChildBoneCount, FDiscMeshBone, nChildren );
SAME( FMeshBone_t, Skeleton.nChildArrayStartIndex, FDiscMeshBone, nFirstChild );
SAME( FMeshBone_t, nFlags, FDiscMeshBone, nFlags );
SAME( FMeshBone_t, nPartID, FDiscMeshBone, nPart );
SAME_SIZE( FMeshBone_t, FDiscMeshBone );

SAME( FMeshLight_t, LightInit.szPerPixelTexName, FDiscMeshLight, szProjectedTexture );
SAME( FMeshLight_t, LightInit.szCoronaTexName, FDiscMeshLight, szCoronaTexture );
SAME( FMeshLight_t, LightInit.nFlags, FDiscMeshLight, nFlags );
SAME( FMeshLight_t, LightInit.nLightID, FDiscMeshLight, nId );
SAME( FMeshLight_t, LightInit.nType, FDiscMeshLight, nType );
SAME( FMeshLight_t, LightInit.nParentBoneIdx, FDiscMeshLight, nBone );
SAME( FMeshLight_t, LightInit.fIntensity, FDiscMeshLight, fIntensity );
SAME( FMeshLight_t, LightInit.Motif, FDiscMeshLight, Motif );
SAME( FMeshLight_t, LightInit.spInfluence, FDiscMeshLight, Reach );
SAME( FMeshLight_t, LightInit.mtxOrientation, FDiscMeshLight, afOrientation );
SAME( FMeshLight_t, LightInit.fSpotInnerRadians, FDiscMeshLight, fInnerAngle );
SAME( FMeshLight_t, LightInit.fSpotOuterRadians, FDiscMeshLight, fOuterAngle );
SAME( FMeshLight_t, LightInit.fCoronaScale, FDiscMeshLight, fCoronaScale );
SAME_SIZE( FMeshLight_t, FDiscMeshLight );

SAME( FDX8MeshTriList_t, nTriCount, FDiscMeshTriangles, nTriangles );
SAME( FDX8MeshTriList_t, nStartVindex, FDiscMeshTriangles, nFirstIndex );
SAME( FDX8MeshTriList_t, nVtxIndexMin, FDiscMeshTriangles, nMinVertex );
SAME( FDX8MeshTriList_t, nVtxIndexRange, FDiscMeshTriangles, nVertices );
SAME_SIZE( FDX8MeshTriList_t, FDiscMeshTriangles );
SAME( FDX8MeshStrip_t, nTriCount, FDiscMeshStrip, nTriangles );
SAME( FDX8MeshStrip_t, nStartVindex, FDiscMeshStrip, nFirstIndex );
SAME( FDX8MeshStrip_t, nVtxIndexMin, FDiscMeshStrip, nMinVertex );
SAME( FDX8MeshStrip_t, nVtxIndexRange, FDiscMeshStrip, nVertices );
SAME_SIZE( FDX8MeshStrip_t, FDiscMeshStrip );

SAME( FkDOP_TriPacket_t, nCollMask, FDiscMeshPacket, nCollisionMask );
SAME( FkDOP_TriPacket_t, nCollType, FDiscMeshPacket, nCollisionType );
SAME( FkDOP_TriPacket_t, nStartVert, FDiscMeshPacket, nFirstIndex );
SAME( FkDOP_TriPacket_t, nVBIdx, FDiscMeshPacket, nVertexBuffer );
SAME( FkDOP_TriPacket_t, nTriCount, FDiscMeshPacket, nTriangles );
SAME_SIZE( FkDOP_TriPacket_t, FDiscMeshPacket );
SAME( FkDOP_Interval_t, fMin, FDiscMeshRange, fMin );
SAME( FkDOP_Interval_t, fMax, FDiscMeshRange, fMax );
SAME_SIZE( FkDOP_Interval_t, FDiscMeshRange );

SAME_IN_32_BIT( FMesh_t, BoundSphere_MS, FDiscMeshHeader, Bounds );
SAME_IN_32_BIT( FMesh_t, vBoundBoxMin_MS, FDiscMeshHeader, afBoxMin );
SAME_IN_32_BIT( FMesh_t, vBoundBoxMax_MS, FDiscMeshHeader, afBoxMax );
SAME_IN_32_BIT( FMesh_t, nFlags, FDiscMeshHeader, nFlags );
SAME_IN_32_BIT( FMesh_t, nMeshCollMask, FDiscMeshHeader, nCollisionMask );
SAME_IN_32_BIT( FMesh_t, nUsedBoneCount, FDiscMeshHeader, nMovingBones );
SAME_IN_32_BIT( FMesh_t, nRootBoneIndex, FDiscMeshHeader, nRootBone );
SAME_IN_32_BIT( FMesh_t, nBoneCount, FDiscMeshHeader, nBones );
SAME_IN_32_BIT( FMesh_t, nSegCount, FDiscMeshHeader, nSegments );
SAME_IN_32_BIT( FMesh_t, nTexLayerIDCount, FDiscMeshHeader, nTexLayers );
SAME_IN_32_BIT( FMesh_t, nTexLayerIDCount_ST, FDiscMeshHeader, anMemoryCounts );
SAME_IN_32_BIT( FMesh_t, nLightCount, FDiscMeshHeader, nLights );
SAME_IN_32_BIT( FMesh_t, nMaterialCount, FDiscMeshHeader, nMaterials );
SAME_IN_32_BIT( FMesh_t, nCollTreeCount, FDiscMeshHeader, nTrees );
SAME_IN_32_BIT( FMesh_t, nLODCount, FDiscMeshHeader, nLods );
SAME_IN_32_BIT( FMesh_t, nShadowLODBias, FDiscMeshHeader, nShadowLodBias );
SAME_IN_32_BIT( FMesh_t, afLODDistance, FDiscMeshHeader, afLodDistance );
SAME_IN_32_BIT( FMesh_t, aSeg, FDiscMeshHeader, nSegmentsOffset );
SAME_IN_32_BIT( FMesh_t, pBoneArray, FDiscMeshHeader, nBonesOffset );
SAME_IN_32_BIT( FMesh_t, pLightArray, FDiscMeshHeader, nLightsOffset );
SAME_IN_32_BIT( FMesh_t, pnSkeletonIndexArray, FDiscMeshHeader, nChildBonesOffset );
SAME_IN_32_BIT( FMesh_t, aMtl, FDiscMeshHeader, nMaterialsOffset );
SAME_IN_32_BIT( FMesh_t, paCollTree, FDiscMeshHeader, nTreesOffset );
SAME_IN_32_BIT( FMesh_t, pTexLayerIDArray, FDiscMeshHeader, nTexLayersOffset );
SAME_IN_32_BIT( FMesh_t, pMeshIS, FDiscMeshHeader, nBufferInfoOffset );
SAME_SIZE_IN_32_BIT( FMesh_t, FDiscMeshHeader );

SAME_IN_32_BIT( FMeshMaterial_t, pnShLightRegisters, FDiscMeshMaterial, nLightRegistersOffset );
SAME_IN_32_BIT( FMeshMaterial_t, pnShSurfaceRegisters, FDiscMeshMaterial, nSurfaceRegistersOffset );
SAME_IN_32_BIT( FMeshMaterial_t, nLightShaderIdx, FDiscMeshMaterial, nLightShader );
SAME_IN_32_BIT( FMeshMaterial_t, nSpecularShaderIdx, FDiscMeshMaterial, nSpecularShader );
SAME_IN_32_BIT( FMeshMaterial_t, nSurfaceShaderIdx, FDiscMeshMaterial, nSurfaceShader );
SAME_IN_32_BIT( FMeshMaterial_t, nPartIDMask, FDiscMeshMaterial, nPartMask );
SAME_IN_32_BIT( FMeshMaterial_t, pPlatformData, FDiscMeshMaterial, nDrawInfoOffset );
SAME_IN_32_BIT( FMeshMaterial_t, nLODMask, FDiscMeshMaterial, nLodMask );
SAME_IN_32_BIT( FMeshMaterial_t, nDepthBiasLevel, FDiscMeshMaterial, nDepthBias );
SAME_IN_32_BIT( FMeshMaterial_t, nBaseSTSets, FDiscMeshMaterial, nBaseUvSets );
SAME_IN_32_BIT( FMeshMaterial_t, nLightMapSTSets, FDiscMeshMaterial, nLightmapUvSets );
SAME_IN_32_BIT( FMeshMaterial_t, anTexLayerIDIndex, FDiscMeshMaterial, anTexLayer );
SAME_IN_32_BIT( FMeshMaterial_t, fAffectAngle, FDiscMeshMaterial, fFacingAngle );
SAME_IN_32_BIT( FMeshMaterial_t, anCompAffectNormal, FDiscMeshMaterial, anFacingNormal );
SAME_IN_32_BIT( FMeshMaterial_t, nAffectBoneID, FDiscMeshMaterial, nFacingBone );
SAME_IN_32_BIT( FMeshMaterial_t, nCompressedRadius, FDiscMeshMaterial, nRadius );
SAME_IN_32_BIT( FMeshMaterial_t, nMtlFlags, FDiscMeshMaterial, nFlags );
SAME_IN_32_BIT( FMeshMaterial_t, nDrawKey, FDiscMeshMaterial, nMemoryDrawKey );
SAME_IN_32_BIT( FMeshMaterial_t, MaterialTint, FDiscMeshMaterial, afTint );
SAME_IN_32_BIT( FMeshMaterial_t, vAverageVertPos, FDiscMeshMaterial, afCenter );
SAME_IN_32_BIT( FMeshMaterial_t, nDLHashKey, FDiscMeshMaterial, nMemoryHash );
SAME_SIZE_IN_32_BIT( FMeshMaterial_t, FDiscMeshMaterial );

SAME_IN_32_BIT( FMeshTexLayerID_t, nTexLayerID, FDiscMeshTexLayer, nId );
SAME_IN_32_BIT( FMeshTexLayerID_t, nFlags, FDiscMeshTexLayer, nFlags );
SAME_IN_32_BIT( FMeshTexLayerID_t, nFlipPageCount, FDiscMeshTexLayer, nPages );
SAME_IN_32_BIT( FMeshTexLayerID_t, nFramesPerFlip, FDiscMeshTexLayer, nFramesPerPage );
SAME_IN_32_BIT( FMeshTexLayerID_t, m_ScrollSTPerSec, FDiscMeshTexLayer, afScroll );
SAME_IN_32_BIT( FMeshTexLayerID_t, m_fUVDegreeRotationPerSec, FDiscMeshTexLayer, fRotation );
SAME_IN_32_BIT( FMeshTexLayerID_t, m_nCompressedUVRotAnchor, FDiscMeshTexLayer, anRotationCenter );
SAME_SIZE_IN_32_BIT( FMeshTexLayerID_t, FDiscMeshTexLayer );

SAME_SIZE_IN_32_BIT( CFTexInst, uint32_t[6] );
SAME_IN_32_BIT( FShTexInst_t, nTextureNameOffset, FDiscTexInst, nNameOffset );
SAME_IN_32_BIT( FShTexInst_t, nTexLayerID, FDiscTexInst, nTexLayer );
SAME_SIZE_IN_32_BIT( FShTexInst_t, FDiscTexInst );

SAME_IN_32_BIT( FDX8MeshMaterial_t, aCluster, FDiscMeshDrawInfo, nClustersOffset );
SAME_IN_32_BIT( FDX8MeshMaterial_t, nClusterCount, FDiscMeshDrawInfo, nClusters );
SAME_SIZE_IN_32_BIT( FDX8MeshMaterial_t, FDiscMeshDrawInfo );
SAME_IN_32_BIT( FDX8MeshCluster_t, nStripCount, FDiscMeshCluster, nStrips );
SAME_IN_32_BIT( FDX8MeshCluster_t, nFlags, FDiscMeshCluster, nFlags );
SAME_IN_32_BIT( FDX8MeshCluster_t, nSegmentIdx, FDiscMeshCluster, nSegment );
SAME_IN_32_BIT( FDX8MeshCluster_t, nVBIndex, FDiscMeshCluster, nVertexBuffer );
SAME_IN_32_BIT( FDX8MeshCluster_t, nIBIndex, FDiscMeshCluster, nIndexBuffer );
SAME_IN_32_BIT( FDX8MeshCluster_t, nPartID, FDiscMeshCluster, nPart );
SAME_IN_32_BIT( FDX8MeshCluster_t, nLODID, FDiscMeshCluster, nLod );
SAME_IN_32_BIT( FDX8MeshCluster_t, TriList, FDiscMeshCluster, Triangles );
SAME_IN_32_BIT( FDX8MeshCluster_t, paStripBuffer, FDiscMeshCluster, nStripsOffset );
SAME_SIZE_IN_32_BIT( FDX8MeshCluster_t, FDiscMeshCluster );

SAME_IN_32_BIT( FDX8Mesh_t, nFlags, FDiscMeshBufferInfo, nFlags );
SAME_IN_32_BIT( FDX8Mesh_t, nVBCount, FDiscMeshBufferInfo, nVertexBuffers );
SAME_IN_32_BIT( FDX8Mesh_t, nIBCount, FDiscMeshBufferInfo, nIndexBuffers );
SAME_IN_32_BIT( FDX8Mesh_t, nDisposableOffset, FDiscMeshBufferInfo, nBuffersOffset );
SAME_IN_32_BIT( FDX8Mesh_t, AtRestBoundSphere_MS, FDiscMeshBufferInfo, Bounds );
SAME_IN_32_BIT( FDX8Mesh_t, aVB, FDiscMeshBufferInfo, nVertexBuffersOffset );
SAME_IN_32_BIT( FDX8Mesh_t, anIndicesCount, FDiscMeshBufferInfo, nIndexCountsOffset );
SAME_IN_32_BIT( FDX8Mesh_t, apDXIB, FDiscMeshBufferInfo, nIndexBuffersOffset );
SAME_SIZE_IN_32_BIT( FDX8Mesh_t, FDiscMeshBufferInfo );
SAME_IN_32_BIT( FDX8VB_t, nVtxCount, FDiscMeshVertexBuffer, nVertices );
SAME_IN_32_BIT( FDX8VB_t, nBytesPerVertex, FDiscMeshVertexBuffer, nVertexBytes );
SAME_IN_32_BIT( FDX8VB_t, nLMTCCount, FDiscMeshVertexBuffer, nLightmapUvs );
SAME_IN_32_BIT( FDX8VB_t, pLMUVStream, FDiscMeshVertexBuffer, nLightmapUvsOffset );
SAME_IN_32_BIT( FDX8VB_t, pBasisStream, FDiscMeshVertexBuffer, nTangentsOffset );
SAME_IN_32_BIT( FDX8VB_t, nInfoIndex, FDiscMeshVertexBuffer, nFormat );
SAME_IN_32_BIT( FDX8VB_t, pDXVB, FDiscMeshVertexBuffer, nVerticesOffset );
SAME_SIZE_IN_32_BIT( FDX8VB_t, FDiscMeshVertexBuffer );

SAME_IN_32_BIT( FkDOP_Tree_t, nSegmentIdx, FDiscMeshTree, nSegment );
SAME_IN_32_BIT( FkDOP_Tree_t, nMasterCollMask, FDiscMeshTree, nCollisionMask );
SAME_IN_32_BIT( FkDOP_Tree_t, nFracBits, FDiscMeshTree, nFractionBits );
SAME_IN_32_BIT( FkDOP_Tree_t, nTreekDOPType, FDiscMeshTree, nHullType );
SAME_IN_32_BIT( FkDOP_Tree_t, nTreeNodeCount, FDiscMeshTree, nNodes );
SAME_IN_32_BIT( FkDOP_Tree_t, pakDOPNodes, FDiscMeshTree, nNodesOffset );
SAME_IN_32_BIT( FkDOP_Tree_t, nRootkDOPType, FDiscMeshTree, nRootHullType );
SAME_IN_32_BIT( FkDOP_Tree_t, nRootkDOPVertCount, FDiscMeshTree, nRootPoints );
SAME_IN_32_BIT( FkDOP_Tree_t, paRootkDOPVerts, FDiscMeshTree, nRootPointsOffset );
SAME_IN_32_BIT( FkDOP_Tree_t, spRootkDOPBounding, FDiscMeshTree, Bounds );
SAME_IN_32_BIT( FkDOP_Tree_t, BoundingCapsule.vStart, FDiscMeshTree, afCapsuleStart );
SAME_IN_32_BIT( FkDOP_Tree_t, BoundingCapsule.vEnd, FDiscMeshTree, afCapsuleEnd );
SAME_IN_32_BIT( FkDOP_Tree_t, BoundingCapsule.fRadius, FDiscMeshTree, fCapsuleRadius );
SAME_IN_32_BIT( FkDOP_Tree_t, paIntervals, FDiscMeshTree, nRangesOffset );
SAME_SIZE_IN_32_BIT( FkDOP_Tree_t, FDiscMeshTree );
SAME_IN_32_BIT( FkDOP_Node_t, pTriData, FDiscMeshNode, nTrianglesOffset );
SAME_IN_32_BIT( FkDOP_Node_t, nCollMask, FDiscMeshNode, nCollisionMask );
SAME_IN_32_BIT( FkDOP_Node_t, nStartkDOPInterval, FDiscMeshNode, nFirstRange );
SAME_IN_32_BIT( FkDOP_Node_t, nTriPacketCount, FDiscMeshNode, nPackets );
SAME_IN_32_BIT( FkDOP_Node_t, nTriCount, FDiscMeshNode, nTrianglesOrChild );
SAME_IN_32_BIT( FkDOP_Node_t, nStartChildIdx, FDiscMeshNode, nTrianglesOrChild );
SAME_SIZE_IN_32_BIT( FkDOP_Node_t, FDiscMeshNode );

#undef SAME
#undef SAME_SIZE
#undef SAME_IN_32_BIT
#undef SAME_SIZE_IN_32_BIT

static_assert( (int)FMESH_MTLFLAG_ANGULAR_EMISSIVE == FDISC_MESH_ANGULAR_GLOW && (int)FMESH_MTLFLAG_ANGULAR_TRANSLUCENCY == FDISC_MESH_ANGULAR_ALPHA &&
			   FDATA_MAX_LOD_MESH_COUNT == FDISC_MESH_MAX_LODS && FKDOP_MAX_VERTS >= FDISC_MESH_MAX_ROOT_POINTS &&
			   FMESH_COLL_NODE_STACK_SIZE > FDISC_MESH_MAX_TREE_DEPTH && (int)FkDOP_6_DOP == 0 && (int)FkDOP_14_DOP == 1, "fdisc_mesh.h is wrong" );


namespace {

// Everything that a mesh consists of, apart from the buffers and the textures. It's all in
// one block of memory, with the FMesh_t first.
struct MeshParts {
	FMesh_t *pMesh;
	FMeshBone_t *pBones;
	FMeshMaterial_t *pMaterials;
	FMeshTexLayerID_t *pTexLayers;
	FShTexInst_t *pTexInsts;
	FDX8Mesh_t *pBufferInfo;
	FDX8MeshMaterial_t *pDrawInfos;
	FDX8MeshCluster_t *pClusters;
	FDX8VB_t *pVertexBuffers;
	CFVec3 **ppCollisionVertices;
	void **ppIndexBuffers;
	FkDOP_Tree_t *pTrees;
	FkDOP_Node_t *pNodes;
	FMeshSeg_t *pSegments;
	FMeshLight_t *pLights;
	u32 *pRegisters;
	CFColorMotif *pMotifs;
	FkDOP_Interval_t *pRanges;
	CFVec3 *pRootPoints;
	u32 *pTriangleData;
	FkDOP_TriPacket_t *pPackets;
	FDX8MeshStrip_t *pStrips;
	u16 *pIndexCounts;
	u8 *pChildBones;
};

struct RegisterCounts {
	u32 nLight;
	u32 nSurface;
};

template< class T >
void PlacePart( T *&pPart, u32 nCount, u8 *pBlock, u32 &nBytes ) {
	nBytes = FMATH_BYTE_ALIGN_UP( nBytes, (u32)alignof( T ) );
	pPart = ( pBlock && nCount ) ? (T *)( pBlock + nBytes ) : nullptr;
	nBytes += (u32)sizeof( T ) * nCount;
}

// Sets the pointers to the parts, and returns the size of the block. Without a block it only
// finds out the size.
u32 PlaceParts( MeshParts &Parts, u8 *pBlock, const FMeshLoad &Load, u32 nRegisters ) {
	const FDiscMesh &Disc = Load.Disc;
	u32 nBytes = 0;

	PlacePart( Parts.pMesh, 1, pBlock, nBytes );
	PlacePart( Parts.pBones, Disc.pHeader->nBones, pBlock, nBytes );
	PlacePart( Parts.pMaterials, Disc.pHeader->nMaterials, pBlock, nBytes );
	PlacePart( Parts.pTexLayers, Disc.pHeader->nTexLayers, pBlock, nBytes );
	PlacePart( Parts.pTexInsts, Load.Shaders.nTexInstCount, pBlock, nBytes );
	PlacePart( Parts.pBufferInfo, 1, pBlock, nBytes );
	PlacePart( Parts.pDrawInfos, Disc.pHeader->nMaterials, pBlock, nBytes );
	PlacePart( Parts.pClusters, Disc.nClusters, pBlock, nBytes );
	PlacePart( Parts.pVertexBuffers, Disc.pBufferInfo->nVertexBuffers, pBlock, nBytes );
	PlacePart( Parts.ppCollisionVertices, Disc.pBufferInfo->nVertexBuffers, pBlock, nBytes );
	PlacePart( Parts.ppIndexBuffers, Disc.pBufferInfo->nIndexBuffers, pBlock, nBytes );
	PlacePart( Parts.pTrees, Disc.pHeader->nTrees, pBlock, nBytes );
	PlacePart( Parts.pNodes, Disc.nNodes, pBlock, nBytes );
	PlacePart( Parts.pSegments, Disc.pHeader->nSegments, pBlock, nBytes );
	PlacePart( Parts.pLights, Disc.pHeader->nLights, pBlock, nBytes );
	PlacePart( Parts.pRegisters, nRegisters, pBlock, nBytes );
	PlacePart( Parts.pMotifs, Load.Shaders.nMotifCount, pBlock, nBytes );
	PlacePart( Parts.pRanges, Disc.nRanges, pBlock, nBytes );
	PlacePart( Parts.pRootPoints, Disc.nRootPoints, pBlock, nBytes );
	PlacePart( Parts.pTriangleData, Disc.nTriangleBytes / 4, pBlock, nBytes );
	PlacePart( Parts.pPackets, Disc.nPackets, pBlock, nBytes );
	PlacePart( Parts.pStrips, Disc.nStrips, pBlock, nBytes );
	PlacePart( Parts.pIndexCounts, Disc.pBufferInfo->nIndexBuffers, pBlock, nBytes );
	PlacePart( Parts.pChildBones, Disc.nChildBones, pBlock, nBytes );

	return nBytes;
}

// For what is the same in memory as in the file.
template< class T, class DiscT >
void Copy( T *pTo, const DiscT *pFrom, u32 nCount = 1 ) {
	static_assert( sizeof( T ) == sizeof( DiscT ), "not the same as in the file" );
	if( nCount ) {
		std::memcpy( (void *)pTo, pFrom, sizeof( T ) * nCount );
	}
}

// Takes the next nCount of a part and fills them from the file. Returns NULL if nCount is 0.
template< class DiscT, class T >
T *Take( T *&pNext, const FDiscView &File, u32 nOffset, u32 nCount ) {
	T *pTaken = nCount ? pNext : nullptr;
	Copy( pTaken, File.GetArray<DiscT>( nOffset, nCount ), nCount );
	pNext += nCount;
	return pTaken;
}

void BuildHeader( const MeshParts &Parts, const FDiscMesh &Disc ) {
	const FDiscMeshHeader &Header = *Disc.pHeader;
	FMesh_t &Mesh = *Parts.pMesh;

	Copy( &Mesh.szName, &Header.szName );
	Copy( &Mesh.BoundSphere_MS, &Header.Bounds );
	Copy( &Mesh.vBoundBoxMin_MS, &Header.afBoxMin );
	Copy( &Mesh.vBoundBoxMax_MS, &Header.afBoxMax );
	Mesh.nFlags = Header.nFlags;
	Mesh.nMeshCollMask = Header.nCollisionMask;
	Mesh.nUsedBoneCount = Header.nMovingBones;
	Mesh.nRootBoneIndex = Header.nRootBone;
	Mesh.nBoneCount = Header.nBones;
	Mesh.nSegCount = Header.nSegments;
	Mesh.nTexLayerIDCount = Header.nTexLayers;
	Mesh.nLightCount = Header.nLights;
	Mesh.nMaterialCount = Header.nMaterials;
	Mesh.nCollTreeCount = Header.nTrees;
	Mesh.nLODCount = Header.nLods;
	Mesh.nShadowLODBias = Header.nShadowLodBias;
	Copy( &Mesh.afLODDistance, &Header.afLodDistance );

	Mesh.aSeg = Parts.pSegments;
	Mesh.pBoneArray = Parts.pBones;
	Mesh.pLightArray = Parts.pLights;
	Mesh.pnSkeletonIndexArray = Parts.pChildBones;
	Mesh.aMtl = Parts.pMaterials;
	Mesh.paCollTree = Parts.pTrees;
	Mesh.pTexLayerIDArray = Parts.pTexLayers;
	Mesh.pMeshIS = Parts.pBufferInfo;

	Copy( Parts.pSegments, Disc.pSegments, Header.nSegments );
	Copy( Parts.pBones, Disc.pBones, Header.nBones );
	Copy( Parts.pLights, Disc.pLights, Header.nLights );
	Copy( Parts.pChildBones, Disc.pChildBones, Disc.nChildBones );

	for( u32 i = 0; i < Header.nTexLayers; i++ ) {
		const FDiscMeshTexLayer &DiscLayer = Disc.pTexLayers[i];
		FMeshTexLayerID_t &Layer = Parts.pTexLayers[i];

		Layer.nTexLayerID = DiscLayer.nId;
		Layer.nFlags = DiscLayer.nFlags;
		Layer.nFlipPageCount = DiscLayer.nPages;
		Layer.nFramesPerFlip = DiscLayer.nFramesPerPage;
		Copy( &Layer.m_ScrollSTPerSec, &DiscLayer.afScroll );
		Layer.m_fUVDegreeRotationPerSec = DiscLayer.fRotation;
		Copy( &Layer.m_nCompressedUVRotAnchor, &DiscLayer.anRotationCenter );
	}
}

// Only what describes the buffers. The buffers themselves are left for the caller.
void BuildBufferInfo( const MeshParts &Parts, const FDiscMesh &Disc ) {
	const FDiscMeshBufferInfo &DiscInfo = *Disc.pBufferInfo;
	FDX8Mesh_t &Info = *Parts.pBufferInfo;

	Info.nFlags = DiscInfo.nFlags;
	Info.nVBCount = DiscInfo.nVertexBuffers;
	Info.nIBCount = DiscInfo.nIndexBuffers;
	Info.nDisposableOffset = DiscInfo.nBuffersOffset;
	Copy( &Info.AtRestBoundSphere_MS, &DiscInfo.Bounds );
	Info.pMesh = Parts.pMesh;
	Info.aVB = Parts.pVertexBuffers;
	Info.apCollVertBuffer = Parts.ppCollisionVertices;
	Info.anIndicesCount = Parts.pIndexCounts;
	Info.apDXIB = Parts.ppIndexBuffers;
	Copy( Parts.pIndexCounts, Disc.pIndexCounts, DiscInfo.nIndexBuffers );

	for( u32 i = 0; i < DiscInfo.nVertexBuffers; i++ ) {
		const FDiscMeshVertexBuffer &DiscBuffer = Disc.pVertexBuffers[i];
		FDX8VB_t &Buffer = Parts.pVertexBuffers[i];

		Buffer.nVtxCount = DiscBuffer.nVertices;
		Buffer.nBytesPerVertex = DiscBuffer.nVertexBytes;
		Buffer.nLMTCCount = DiscBuffer.nLightmapUvs;
		Buffer.nInfoIndex = DiscBuffer.nFormat;
	}
}

// What the shader registers refer to.
void BuildRegisterTargets( const FShadersMeshLoad_t &Shaders ) {
	for( u32 i = 0; i < Shaders.nTexInstCount; i++ ) {
		const auto &DiscTexInst = *Shaders.pFile->Get<FDiscTexInst>( Shaders.pnTexInstOffsets[i] );
		FShTexInst_t &TexInst = Shaders.paTexInsts[i];

		TexInst.TexInst.SetToDefaults();
		TexInst.TexInst.SetFlags( DiscTexInst.nFlags );
		TexInst.TexInst.SetMipmapBias( DiscTexInst.fMipmapBias );
		TexInst.nTextureNameOffset = DiscTexInst.nNameOffset;
		TexInst.nTexLayerID = DiscTexInst.nTexLayer;
	}

	for( u32 i = 0; i < Shaders.nMotifCount; i++ ) {
		Copy( &Shaders.paMotifs[i], Shaders.pFile->Get<FDiscMotif>( Shaders.pnMotifOffsets[i] ) );
	}
}

// Next is a copy because it moves along: its pointers are to what hasn't been used yet.
void BuildMaterials( MeshParts Next, const FDiscMesh &Disc, const FDiscView &File, const RegisterCounts *pCounts ) {
	for( u32 i = 0; i < Disc.pHeader->nMaterials; i++ ) {
		const FDiscMeshMaterial &DiscMaterial = Disc.pMaterials[i];
		FMeshMaterial_t &Material = Next.pMaterials[i];

		// The light registers have to come right after the surface registers, like in the file.
		// fdx8sh.cpp reads the third register of shaders with only two, and expects the first
		// light register there, which is 0.
		Material.pnShSurfaceRegisters = Take<uint32_t>( Next.pRegisters, File, DiscMaterial.nSurfaceRegistersOffset, pCounts[i].nSurface );
		Material.pnShLightRegisters = Take<uint32_t>( Next.pRegisters, File, DiscMaterial.nLightRegistersOffset, pCounts[i].nLight );
		Material.nLightShaderIdx = DiscMaterial.nLightShader;
		Material.nSpecularShaderIdx = DiscMaterial.nSpecularShader;
		Material.nSurfaceShaderIdx = DiscMaterial.nSurfaceShader;
		Material.nPartIDMask = DiscMaterial.nPartMask;
		Material.pPlatformData = &Next.pDrawInfos[i];
		Material.nLODMask = DiscMaterial.nLodMask;
		Material.nDepthBiasLevel = DiscMaterial.nDepthBias;
		Material.nBaseSTSets = DiscMaterial.nBaseUvSets;
		Material.nLightMapSTSets = DiscMaterial.nLightmapUvSets;
		Copy( &Material.anTexLayerIDIndex, &DiscMaterial.anTexLayer );
		Material.fAffectAngle = DiscMaterial.fFacingAngle;
		Copy( &Material.anCompAffectNormal, &DiscMaterial.anFacingNormal );
		Material.nAffectBoneID = (s8)DiscMaterial.nFacingBone;
		Material.nCompressedRadius = DiscMaterial.nRadius;
		Material.nMtlFlags = DiscMaterial.nFlags;
		Material.nDrawKey = DiscMaterial.nMemoryDrawKey;
		Copy( &Material.MaterialTint, &DiscMaterial.afTint );
		Copy( &Material.vAverageVertPos, &DiscMaterial.afCenter );

		const auto &DiscInfo = *File.Get<FDiscMeshDrawInfo>( DiscMaterial.nDrawInfoOffset );
		const auto *pDiscClusters = File.GetArray<FDiscMeshCluster>( DiscInfo.nClustersOffset, DiscInfo.nClusters );
		FDX8MeshCluster_t *pClusters = Next.pClusters;

		Next.pDrawInfos[i].aCluster = DiscInfo.nClusters ? pClusters : nullptr;
		Next.pDrawInfos[i].nClusterCount = DiscInfo.nClusters;
		Next.pClusters += DiscInfo.nClusters;

		for( u32 j = 0; j < DiscInfo.nClusters; j++ ) {
			const FDiscMeshCluster &DiscCluster = pDiscClusters[j];
			FDX8MeshCluster_t &Cluster = pClusters[j];

			Cluster.nStripCount = DiscCluster.nStrips;
			Cluster.nFlags = DiscCluster.nFlags;
			Cluster.nSegmentIdx = DiscCluster.nSegment;
			Cluster.nVBIndex = DiscCluster.nVertexBuffer;
			Cluster.nIBIndex = DiscCluster.nIndexBuffer;
			Cluster.nPartID = DiscCluster.nPart;
			Cluster.nLODID = DiscCluster.nLod;
			Copy( &Cluster.TriList, &DiscCluster.Triangles );
			Cluster.paStripBuffer = Take<FDiscMeshStrip>( Next.pStrips, File, DiscCluster.nStripsOffset, DiscCluster.nStrips );
		}
	}
}

// The trees of hulls and triangles for collisions. Next is as in BuildMaterials.
void BuildTrees( MeshParts Next, const FDiscMesh &Disc, const FDiscView &File ) {
	for( u32 i = 0; i < Disc.pHeader->nTrees; i++ ) {
		const FDiscMeshTree &DiscTree = Disc.pTrees[i];
		FkDOP_Tree_t &Tree = Next.pTrees[i];

		Tree.nFlags = DiscTree.nFlags;
		Tree.nSegmentIdx = DiscTree.nSegment;
		Tree.nMasterCollMask = DiscTree.nCollisionMask;
		Tree.nFracBits = DiscTree.nFractionBits;
		Tree.nTreekDOPType = DiscTree.nHullType;
		Tree.nTreeNodeCount = DiscTree.nNodes;
		Tree.nRootkDOPType = DiscTree.nRootHullType;
		Tree.nRootkDOPVertCount = DiscTree.nRootPoints;
		Tree.paRootkDOPVerts = Take<float[3]>( Next.pRootPoints, File, DiscTree.nRootPointsOffset, DiscTree.nRootPoints );
		Copy( &Tree.spRootkDOPBounding, &DiscTree.Bounds );
		Copy( &Tree.BoundingCapsule.vStart, &DiscTree.afCapsuleStart );
		Copy( &Tree.BoundingCapsule.vEnd, &DiscTree.afCapsuleEnd );
		Tree.BoundingCapsule.fRadius = DiscTree.fCapsuleRadius;
		Tree.paIntervals = Take<FDiscMeshRange>( Next.pRanges, File, DiscTree.nRangesOffset, DiscTree.nNodes * fdisc_GetMeshHullAxes( DiscTree.nHullType ) );

		const auto *pDiscNodes = File.GetArray<FDiscMeshNode>( DiscTree.nNodesOffset, DiscTree.nNodes );
		Tree.pakDOPNodes = Next.pNodes;
		Next.pNodes += DiscTree.nNodes;

		for( u32 j = 0; j < DiscTree.nNodes; j++ ) {
			const FDiscMeshNode &DiscNode = pDiscNodes[j];
			FkDOP_Node_t &Node = Tree.pakDOPNodes[j];

			Node.nCollMask = DiscNode.nCollisionMask;
			Node.nStartkDOPInterval = DiscNode.nFirstRange;
			Node.nTriPacketCount = DiscNode.nPackets;
			Node.nTriCount = DiscNode.nTrianglesOrChild;		// Or nStartChildIdx

			if( DiscNode.nPacketsOffset ) {
				Node.paPackets = Take<FDiscMeshPacket>( Next.pPackets, File, DiscNode.nPacketsOffset, DiscNode.nPackets );
				Node.pTriData = Take<uint32_t>( Next.pTriangleData, File, DiscNode.nTrianglesOffset, fdisc_GetMeshTriangleBytes( DiscNode.nTrianglesOrChild ) / 4 );
			}
		}
	}
}

// fdisc_ReadMesh can't check these, because it doesn't know the vertex formats.
bool AreVertexFormatsGood( const FDiscMesh &Disc ) {
	for( u32 i = 0; i < Disc.pBufferInfo->nVertexBuffers; i++ ) {
		const FDiscMeshVertexBuffer &Buffer = Disc.pVertexBuffers[i];
		if( Buffer.nFormat < 0 || Buffer.nFormat >= FDX8VB_TYPE_COUNT || Buffer.nVertexBytes != FDX8VB_InfoTable[Buffer.nFormat].nVtxBytes ) {
			return false;
		}
	}

	return true;
}

}	// namespace


BOOL fmeshload_Build( const FDiscView &File, cchar *pszResName, FMeshLoad *pLoad ) {
	*pLoad = {};

	FDiscMesh &Disc = pLoad->Disc;
	if( !fdisc_ReadMesh( File, &Disc ) || !AreVertexFormatsGood( Disc ) ) {
		DEVPRINTF( "fmeshload: mesh '%s' is damaged.\n", pszResName );
		return FALSE;
	}

	// Find out what the registers need.
	FShadersMeshLoad_t &Shaders = pLoad->Shaders;
	const u32 nMaterials = Disc.pHeader->nMaterials;
	const u32 nMaxTargets = nMaterials * FSHADERS_MAX_TARGETS_PER_MTL;
	RegisterCounts *pCounts = nullptr;
	u32 nRegisters = 0;

	Shaders.pFile = &File;
	if( nMaterials ) {
		pCounts = (RegisterCounts *)fmem_Alloc( sizeof( RegisterCounts ) * nMaterials );
		Shaders.pnTexInstOffsets = (u32 *)fmem_Alloc( sizeof( u32 ) * nMaxTargets );
		Shaders.pnMotifOffsets = (u32 *)fmem_Alloc( sizeof( u32 ) * nMaxTargets );
		if( !pCounts || !Shaders.pnTexInstOffsets || !Shaders.pnMotifOffsets ) {
			return FALSE;
		}
	}
	for( u32 i = 0; i < nMaterials; i++ ) {
		if( !fshaders_ReadRegisters( &Shaders, &Disc.pMaterials[i], &pCounts[i].nLight, &pCounts[i].nSurface ) ) {
			DEVPRINTF( "fmeshload: material %u of mesh '%s' is damaged.\n", i, pszResName );
			return FALSE;
		}
		nRegisters += pCounts[i].nLight + pCounts[i].nSurface;
	}

	MeshParts Parts;
	u8 *pBlock = (u8 *)fres_AlignedAllocAndZero( PlaceParts( Parts, nullptr, *pLoad, nRegisters ), FCLASS_BYTE_ALIGN );
	if( !pBlock ) {
		return FALSE;
	}
	PlaceParts( Parts, pBlock, *pLoad, nRegisters );

	Shaders.pMesh = Parts.pMesh;
	Shaders.paTexInsts = Parts.pTexInsts;
	Shaders.paMotifs = Parts.pMotifs;

	BuildHeader( Parts, Disc );
	BuildBufferInfo( Parts, Disc );
	BuildRegisterTargets( Shaders );
	BuildMaterials( Parts, Disc, File, pCounts );
	BuildTrees( Parts, Disc, File );

	return TRUE;
}
