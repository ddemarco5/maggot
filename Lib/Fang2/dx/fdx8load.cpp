//////////////////////////////////////////////////////////////////////////////////////
// fdx8load.cpp - Fang DX module responsible for converting data fresh off the disk
//                into the engine format.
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
// 10/22/00 Ranck       Created.
//////////////////////////////////////////////////////////////////////////////////////
// PC port: Lib/Canine/mesh/fmeshload.cpp now checks the file and builds the mesh, and the
// rest of this file is to follow.

#include "fang.h"
#include "fdata.h"
#include "fdx8load.h"
#include "fdx8vb.h"
#include "fdx8mesh.h"
#include "fmesh_coll.h"
#include "fshaders.h"
#include "fRenderSort.h"
#include "fmeshload.h"


static BOOL _bModuleInitialized;
static BOOL _bWindowCreated;


//
//
//
BOOL fdx8load_ModuleStartup( void ) 
{
	FASSERT( !_bModuleInitialized );

	_bWindowCreated = FALSE;
	_bModuleInitialized = TRUE;

	return TRUE;
}

//
//
//
void fdx8load_ModuleShutdown( void ) 
{
	FASSERT( _bModuleInitialized );

	_bModuleInitialized = FALSE;
}


// PC port: does what fmeshload_Build() leaves to its caller. On failure it can leave some of
// the buffers behind, which fdx8load_Destroy() releases.
static BOOL _FinishMesh( const FDiscView &File, const FMeshLoad &Load ) 
{
	u32 i, ii;
	HRESULT hResult;
	BYTE *pData;

	FMesh_t *pNewMesh = Load.Shaders.pMesh;
	FDX8Mesh_t *pDX8Mesh = pNewMesh->pMeshIS;

	// Track the usage of scrolling and flipping
	pNewMesh->nTexLayerIDCount_ST = 0;
	pNewMesh->nTexLayerIDCount_Flip = 0;
	for ( i = 0; i < pNewMesh->nTexLayerIDCount; i++ ) 
	{
		if ( pNewMesh->pTexLayerIDArray[i].nFlags & FMESH_TEXLAYERIDFLAG_USE_ST_INFO ) 
		{
			pNewMesh->nTexLayerIDCount_ST++;
		}
			
		if ( pNewMesh->pTexLayerIDArray[i].nFlags & FMESH_TEXLAYERIDFLAG_USE_FLIP_INFO ) 
		{
			pNewMesh->nTexLayerIDCount_Flip++;
		}
	}
	
	for ( i = 0; i < pNewMesh->nMaterialCount; i++ ) 
	{
		fshaders_FixupLightRegisters( &Load.Shaders, pNewMesh->aMtl[i].nLightShaderIdx, pNewMesh->aMtl[i].nSpecularShaderIdx, pNewMesh->aMtl[i].pnShLightRegisters );
		fshaders_FixupSurfaceRegisters( &Load.Shaders, pNewMesh->aMtl[i].nSurfaceShaderIdx, pNewMesh->aMtl[i].pnShSurfaceRegisters );
		
		pNewMesh->aMtl[i].nDLHashKey = frs_GenerateMaterialDLHash( &pNewMesh->aMtl[i] );
	}

	for ( i = 0; i < pDX8Mesh->nIBCount; i++ )
	{
		if ( pDX8Mesh->anIndicesCount[i] )
		{
			// Build a DX index buffer
			IDirect3DIndexBuffer8 *pActualIB;
			u32 nIBSize = pDX8Mesh->anIndicesCount[i] * sizeof( u16 );
			hResult = FDX8_pDev->CreateIndexBuffer( nIBSize, 
										D3DUSAGE_WRITEONLY, 
										D3DFMT_INDEX16, 
										D3DPOOL_MANAGED, 
										&pActualIB );

			if ( hResult != D3D_OK )
			{
				return FALSE;
			}

			pDX8Mesh->apDXIB[i] = pActualIB;

			if ( pActualIB->Lock( 0, 0, (void **)&pData, 0 ) != D3D_OK )
			{
				return FALSE;
			}
			fang_MemCopy( pData, File.GetArray<uint16_t>( Load.Disc.pIndexBufferOffsets[i], pDX8Mesh->anIndicesCount[i] ), nIBSize );
			pActualIB->Unlock();
		}
	}

	for ( i = 0; i < pDX8Mesh->nVBCount; i++ )
	{
		const FDiscMeshVertexBuffer &DiscVB = Load.Disc.pVertexBuffers[i];

		if ( DiscVB.nLightmapUvsOffset )
		{
			// Build a DX vertex buffer
			u32 nSTBytes = sizeof(FDX8LightMapST_t) * pDX8Mesh->aVB[i].nLMTCCount * pDX8Mesh->aVB[i].nVtxCount;
			IDirect3DVertexBuffer8 *pSTBuffer;
			hResult = FDX8_pDev->CreateVertexBuffer( nSTBytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &pSTBuffer );
			if ( hResult != D3D_OK )
			{
				// Failed to create VB...
				return FALSE;
			}

			pDX8Mesh->aVB[i].pLMUVStream = pSTBuffer;

			pData = NULL;
			pSTBuffer->Lock( 0, 0, (void **)&pData, 0 );
			if ( !pData )
			{
				return FALSE;
			}
			fang_MemCopy( pData, File.Get<u8>( DiscVB.nLightmapUvsOffset ), nSTBytes );

			pSTBuffer->Unlock();
		}

		if ( DiscVB.nTangentsOffset )
		{
			// Build a DX vertex buffer
			u32 nBasisBytes = sizeof(FDX8BasisVectors_t) * pDX8Mesh->aVB[i].nVtxCount;
			IDirect3DVertexBuffer8 *pBasisBuffer;
			hResult = FDX8_pDev->CreateVertexBuffer( nBasisBytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &pBasisBuffer );
			if ( hResult != D3D_OK )
			{
				// Failed to create VB...
				return FALSE;
			}

			pDX8Mesh->aVB[i].pBasisStream = pBasisBuffer;

			pData = NULL;
			pBasisBuffer->Lock( 0, 0, (void **)&pData, 0 );
			if ( !pData )
			{
				return FALSE;
			}
			fang_MemCopy( pData, File.Get<u8>( DiscVB.nTangentsOffset ), nBasisBytes );

			pBasisBuffer->Unlock();
		}

		// Build a DX vertex buffer
		const u8 *pActualVerts = File.Get<u8>( DiscVB.nVerticesOffset );
		u32 nVBSize = pDX8Mesh->aVB[i].nVtxCount * pDX8Mesh->aVB[i].nBytesPerVertex;
		if( !fdx8vb_CreateFVF( &pDX8Mesh->aVB[i], 
								pDX8Mesh->aVB[i].nVtxCount, 
								pDX8Mesh->aVB[i].nInfoIndex, 
								FALSE, 
								FALSE ) ) 
		{
				// Failed to create VB...
				return FALSE;
		}

		// Copy the vert data into the vert buffer
		pData = (BYTE *)fdx8vb_LockEntireVB( &pDX8Mesh->aVB[i] );
		if ( !pData )
		{
			return FALSE;
		}
		fang_MemCopy( pData, pActualVerts, nVBSize );
		fdx8vb_Unlock( &pDX8Mesh->aVB[i] );

		// Setup the collision vert buffer
		pDX8Mesh->apCollVertBuffer[i] = (CFVec3 *)fres_Alloc( sizeof(CFVec3) * pDX8Mesh->aVB[i].nVtxCount );
		if ( !pDX8Mesh->apCollVertBuffer[i] )
		{
			return FALSE;
		}
		CFVec3 *pVert = pDX8Mesh->apCollVertBuffer[i];
		const u8 *pSource = pActualVerts;
		for ( ii = 0; ii < pDX8Mesh->aVB[i].nVtxCount; ii++, pVert++ )
		{
			(*pVert) = *((const CFVec3 *)pSource);
			pSource += pDX8Mesh->aVB[i].nBytesPerVertex;
		}
	}

	return TRUE;
}


//
//
//
FMesh_t *fdx8load_Create( const void *pLoadedFile, u32 nLoadedBytes, cchar *pszResName ) 
{
	FResFrame_t Frame = fres_GetFrame();
	FMemFrame_t MemFrame = fmem_GetFrame();

	FDiscView File( pLoadedFile, nLoadedBytes );
	FMeshLoad Load;

	BOOL bSuccess = fmeshload_Build( File, pszResName, &Load ) && _FinishMesh( File, Load );
	fmem_ReleaseFrame( MemFrame );

	if ( !bSuccess )
	{
		if ( Load.Shaders.pMesh )
		{
			fdx8load_Destroy( Load.Shaders.pMesh );
		}
		fres_ReleaseFrame( Frame );
		return NULL;
	}

	return Load.Shaders.pMesh;
}


//
//
//
void fdx8load_Destroy( FMesh_t *pMesh ) 
{
	FDX8Mesh_t *pMeshIS;

	FASSERT( pMesh );

	pMeshIS = pMesh->pMeshIS;
	if( pMeshIS == NULL ) 
	{
		return;
	}

	if( pMeshIS) 
	{
		u32 i;
		for( i = 0; i < pMeshIS->nVBCount; i++ ) 
		{
			fdx8vb_Destroy( &pMeshIS->aVB[i] );
		}

		for( i = 0; i < pMeshIS->nIBCount; i++ ) 
		{
			if( pMeshIS->apDXIB[i] ) 
			{
				((IDirect3DIndexBuffer8 *)pMeshIS->apDXIB[i])->Release();
				pMeshIS->apDXIB[i] = NULL;
			}
		}
	}
}

