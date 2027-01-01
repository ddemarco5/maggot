//////////////////////////////////////////////////////////////////////////////////////
// frenderback_vk.cpp - The rest of what the engine needs from Canine's Vulkan renderer: starting
// it (frenderback.h), matrices and point sprites.
//
// TODO: Point sprites (step 5m in docs/PORT_PLAN.md).
//////////////////////////////////////////////////////////////////////////////////////

#include "frenderback.h"

#include "fpsprite.h"
#include "fvk_draw.h"
#include "fxfm.h"


BOOL frenderback_ModuleStartup( void ) {
	return fmesh_vk_ModuleStartup();
}

void frenderback_ModuleShutdown( void ) {
}

cchar *frenderback_GetName( void ) {
	return "vulkan";
}

cchar *frenderback_GetProblem( void ) {
	return fvk_device_GetProblem();
}

void frenderback_ResetState( void ) {
}


// Each draw asks for the matrices of that moment, so there is nothing to do when they change.
void frenderback_UpdateView( void ) {
}

void frenderback_ForgetTextures( void ) {
}

void frenderback_ForgetVertexBuffer( void ) {
}


// TODO: See what calls this, and whether it needs something (step 5g in docs/PORT_PLAN.md).
void fxfm_SetViewAndWorldSpaceModelMatrices( void ) {
}


void fxfm_vk_GetModelToView( CFMtx43A *pModelToView ) {
	CFMtx43A View( FXfm_pView->m_MtxF );
	if( FXfm_pMirrorMtx ) {
		View.Mul( *FXfm_pMirrorMtx );
	}
	pModelToView->Mul( View, FXfm_pModel->m_MtxF );
}


// The point sprites of a particle effect. Returns which planes of the viewport they can cross.
FViewportPlanesMask_t CFPSpriteGroup::Render( BOOL bPerformFrustumTest, FViewportPlanesMask_t nCrossesPlanesMask, CFMtx43A *pMirrorMtx ) {
	FVK_NOT_DRAWN_YET();
	return nCrossesPlanesMask;
}


// Point sprites have no state that stays from one group to the next.
void fpsprite_Renderer_Open( void ) {
}

void fpsprite_Renderer_Close( void ) {
}

u32 fpsprite_Renderer_GetStateSize( void ) {
	return 0;
}

void fpsprite_Renderer_GetState( void *pDestState ) {
}

void fpsprite_Renderer_SetState( const void *pState ) {
}

void fpsprite_Renderer_SetDefaultState( void ) {
}
