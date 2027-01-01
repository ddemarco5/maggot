//////////////////////////////////////////////////////////////////////////////////////
// fmesh_vk.cpp - Canine's meshes, for the Vulkan renderer.
//
// A mesh is loaded with everything but the buffers to draw it from. That includes the
// positions of its vertices, which the collision code needs.
//
// TODO: The buffers, and drawing (steps 5g and later in docs/PORT_PLAN.md).
//////////////////////////////////////////////////////////////////////////////////////

#include "fmesh.h"

#include "fmeshbuffers.h"
#include "fmeshload.h"
#include "fres.h"
#include "fresload.h"
#include "fvk.h"
#include "fxfm.h"


u32 FMesh_nLastSurfaceMaterialCRC;


namespace {

// How many lights can be on a mesh at once
constexpr u32 _MAX_LIGHTS = 6;

FResLoadReg_t _Loader;


bool _MakeCollisionVertices( const FDiscView &File, const FMeshLoad &Load ) {
	FMeshBuffers *pBuffers = Load.pMesh->pMeshIS;
	for( u32 i = 0; i < pBuffers->nVBCount; ++i ) {
		const u32 nVertices = pBuffers->aVB[i].nVtxCount;
		const u32 nVertexBytes = pBuffers->aVB[i].nBytesPerVertex;
		const u8 *pVertices = File.GetArray<u8>( Load.Disc.pVertexBuffers[i].nVerticesOffset, (size_t)nVertices * nVertexBytes );
		CFVec3 *pPositions = (CFVec3 *)fres_Alloc( sizeof( CFVec3 ) * nVertices );
		if( !pVertices || !pPositions ) {
			return false;
		}

		// Every vertex starts with its position.
		for( u32 nVertex = 0; nVertex < nVertices; ++nVertex ) {
			pPositions[nVertex] = *(const CFVec3 *)( pVertices + (size_t)nVertex * nVertexBytes );
		}
		pBuffers->apCollVertBuffer[i] = pPositions;
	}
	return true;
}


BOOL _LoadMesh( FResHandle_t hRes, void *pLoadedBase, u32 nLoadedBytes, cchar *pszResName ) {
	const FDiscView File( pLoadedBase, nLoadedBytes );
	const FResFrame_t ResFrame = fres_GetFrame();
	const FMemFrame_t MemFrame = fmem_GetFrame();

	FMeshLoad Load;
	const bool bOK = fmeshload_Build( File, pszResName, &Load ) && _MakeCollisionVertices( File, Load );
	fmem_ReleaseFrame( MemFrame );
	if( !bOK ) {
		fres_ReleaseFrame( ResFrame );
		return FALSE;
	}

	if( hRes != FRES_NULLHANDLE ) {
		fres_SetBase( hRes, Load.pMesh );
	}
	return TRUE;
}

}	// namespace


BOOL fmesh_vk_ModuleStartup( void ) {
	FMesh_nMaxMeshLights = _MAX_LIGHTS;

	_Loader = {};
	fres_CopyType( _Loader.sResType, FMESH_RESTYPE );
	_Loader.pszFileExtension = "ape";
	_Loader.nMemType = FRESLOAD_MEMTYPE_TEMP;
	_Loader.nAlignment = 16;
	_Loader.pFcnCreate = _LoadMesh;
	return fresload_RegisterHandler( &_Loader );
}


// White light on everything, until the game sets its own.
void fmesh_vk_WindowCreated( void ) {
	FMesh_AmbientMotif.nMotifIndex = 0;
	FMesh_AmbientMotif.fAlpha = 1.0f;
	fmesh_Ambient_Set( 1.0f, 1.0f, 1.0f, 1.0f );
}


CFMeshInst::~CFMeshInst( void ) {
}


// The mesh has its lighting in these colors, so the other lights leave it alone.
void CFMeshInst::SetColorStreams( u32 nStreamCount, ColorStream_t *paStreams ) {
	FVK_NOT_DRAWN_YET();
	if( nStreamCount == m_pMesh->pMeshIS->nVBCount ) {
		m_nFlags |= FMESHINST_FLAG_VERT_RADIOSITY;
	}
}


// Only the Xbox streams textures.
void CFMeshInst::CacheMeshData( u32 nPriority ) {
}


// Remembers where the mesh is, for when it is drawn later in the frame.
BOOL CFMeshInst::DrawPrep_P( BOOL bFlushImmediate ) {
	if( m_nFlags & ( FMESHINST_FLAG_POSTER_X | FMESHINST_FLAG_POSTER_Y | FMESHINST_FLAG_POSTER_Z ) ) {
		// It always faces the camera. PushXfm works out how.
		const u8 nPushed = PushXfm();
		m_PosMtx.Set( FXfm_pModel->m_MtxF );
		m_fMatrixScale = FXfm_pModel->m_fScaleF;
		CFXfm::PopModel( nPushed );
	} else {
		m_PosMtx.Set( m_Xfm.m_MtxF );
		m_fMatrixScale = m_Xfm.m_fScaleF;
	}
	return TRUE;
}


BOOL fmesh_FlushDrawPrep( void ) {
	return TRUE;
}


void CFMeshInst::AddShaderLights( void ) {
	FVK_NOT_DRAWN_YET();
}

void CFMeshInst::DrawAllMaterials_P( FViewportPlanesMask_t nCrossesPlanesMask ) {
	FVK_NOT_DRAWN_YET();
}

BOOL CFMeshInst::DrawMaterialLight_P( FViewportPlanesMask_t nCrossesPlanesMask, FMeshMaterial_t *pMaterial, u32 nLODIndex ) {
	FVK_NOT_DRAWN_YET();
	return TRUE;
}

void CFMeshInst::DrawMaterialSurface_P( FViewportPlanesMask_t nCrossesPlanesMask, FMeshMaterial_t *pMaterial, u32 nLODIndex ) {
	FVK_NOT_DRAWN_YET();
}

void CFMeshInst::DrawMaterialTranslucency_P( FViewportPlanesMask_t nCrossesPlanesMask, FMeshMaterial_t *pMaterial, u32 nLODIndex ) {
	FVK_NOT_DRAWN_YET();
}

void CFMeshInst::DrawShadow_P( FViewportPlanesMask_t nCrossesPlanesMask, FMeshMaterial_t *pMaterial, u32 nLODIndex ) {
	FVK_NOT_DRAWN_YET();
}


extern void fmesh_Renderer_Open( void );
extern void fmesh_Renderer_Close( void );

void fmesh_Renderer_Open( void ) {
}

void fmesh_Renderer_Close( void ) {
}
