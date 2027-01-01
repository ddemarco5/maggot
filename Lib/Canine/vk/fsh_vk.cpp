//////////////////////////////////////////////////////////////////////////////////////
// fsh_vk.cpp - Canine's materials, lighting, shadows and liquids (fsh.h, fshadow.h), for the
// Vulkan renderer.
//
// TODO: Nothing is drawn yet. Materials are step 5h in docs/PORT_PLAN.md, fog is 5j, shadows
// are 5k, and liquids and reflections are 5n.
//////////////////////////////////////////////////////////////////////////////////////

#include "fsh.h"

#include "fshadow.h"
#include "fvk.h"


BOOL FSh_bSurfaceOnly;
BOOL FSh_bAlphaOut;
BOOL FSh_bInvAlpha_Emissive;
FSh_ShaderFlags_e FSh_shaderFlags = FSh_RENDER_ALL;
CFVec3A FSh_PlayerPos;


namespace {

bool _bFogEnabled;		// The game saves this and sets it again

}	// namespace


//////////////////////////////////////////////////////////////////////////////////////
// Materials
//////////////////////////////////////////////////////////////////////////////////////

BOOL fsh_SetShader( u32 shaderID, u32 diffuseID, u32 specID, u32 passIdx ) {
	return TRUE;
}

BOOL fsh_SetSurfaceShader( u32 shaderID ) {
	return TRUE;
}

void fsh_SetDepthBias( u32 nBias ) {
}

void fsh_ZWriteEnable( BOOL bEnable ) {
}

void fsh_SetLayerAlpha( f32 fAlpha ) {
}

void fsh_SetSurfaceColor( f32 fRed, f32 fGreen, f32 fBlue, f32 fAlpha ) {
}


void fsh_TexCoordMtx_ResetList( void ) {
}

void fsh_TexCoordMtx_Add( u32 nTexLayerID, const CFMtx43 *pTexCoordMtx ) {
}

void fsh_TexOverride_ResetList( void ) {
}

void fsh_TexOverride_Add( u32 nTexLayerID, CFTexInst *pTexInst ) {
}


//////////////////////////////////////////////////////////////////////////////////////
// Fog
//////////////////////////////////////////////////////////////////////////////////////

void fsh_Fog_Enable( BOOL bEnable, BOOL bForce ) {
	_bFogEnabled = bEnable != FALSE;
}

BOOL fsh_Fog_IsEnabled( void ) {
	return _bFogEnabled;
}

void fsh_Fog_SetParam( f32 fNearZ, f32 fFarZ, f32 fMinY, f32 fMaxY, f32 fDensity, CFColorRGB &FogClr, CFTexInst *pFogTex ) {
}

void fsh_RenderFogPass( void ) {
	FVK_NOT_DRAWN_YET();
}


//////////////////////////////////////////////////////////////////////////////////////
// Shadows
//////////////////////////////////////////////////////////////////////////////////////

void fshadow_ClearLightList( void ) {
}

void fshadow_ClearVolumeList( void ) {
}

void fshadow_SubmitLight( CFLight *pLight, CFMeshInst *pMesh ) {
}

void fshadow_EndSubmit( void ) {
}

void fshadow_SaveVolumeLightList( CFWorldLight *apVolumeLights[], u32 nVolumeLightCount, CFMeshInst *pWorldGeo ) {
}

void fshadow_BeginShadowRender( void ) {
	FVK_NOT_DRAWN_YET();
}

void fshadow_EndShadowRender( void ) {
}


//////////////////////////////////////////////////////////////////////////////////////
// Liquids and reflections
//////////////////////////////////////////////////////////////////////////////////////

// Returns a number for the other functions.
u32 fsh_AddRenderPlane( CFVec3 *pQuad, u32 nType, BOOL bFlip, CFColorRGB *fogClr, f32 fFogDensity, f32 fGeoCullDist,
						f32 fOpacity, f32 fTile, f32 fRadius, CFTexInst *pLayer0, CFTexInst *pLayer1 ) {
	return 0;
}

void fsh_ChangeRenderPlane( u32 nPlaneID, CFVec3 *pQuad, CFColorRGB *fogClr, f32 fFogDensity ) {
}

void fsh_ActivateRenderPlane( u32 nPlaneID, BOOL bActive ) {
}

void fsh_RenderPlane( u32 nPlaneID, f32 fScaleU, f32 fScaleV, f32 fScrollU, f32 fScrollV, CFTexInst *pEMBM, f32 fGlowScale, f32 fBumpTile ) {
	FVK_NOT_DRAWN_YET();
}

void fsh_DrawLiquidMesh( u32 nType, u16 nVtx, u16 nPrim, void *pMesh, u16 *pIdx, CFColorRGB *pClr, f32 fOpacity, CFVec3 &vFwd,
						 CFTexInst *pLayer0, CFTexInst *pLayer1, CFTexInst *pEMBM ) {
	FVK_NOT_DRAWN_YET();
}


void fsh_SetReflectTex( CFTexInst *pTex ) {
}

// A mesh that this returns NULL for has no reflections.
CFTexInst *fsh_GetSReflectTarget( f32 fSize, void *pUser ) {
	return nullptr;
}

void fsh_CreateSReflectTarget( void *pUserData ) {
}

void fsh_ActivateFullScrTargets( BOOL bActivate ) {
}
