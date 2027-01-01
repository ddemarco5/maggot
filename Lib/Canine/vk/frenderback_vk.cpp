//////////////////////////////////////////////////////////////////////////////////////
// frenderback_vk.cpp - The rest of what the engine needs from Canine's Vulkan renderer: starting
// it (frenderback.h), matrices and point sprites.
//
// TODO: Matrices are step 5e in docs/PORT_PLAN.md, and point sprites are 5m.
//////////////////////////////////////////////////////////////////////////////////////

#include "frenderback.h"

#include "fpsprite.h"
#include "fvk_device.h"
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


void frenderback_UpdateView( void ) {
}

void frenderback_ForgetTextures( void ) {
}

void frenderback_ForgetVertexBuffer( void ) {
}


void fxfm_SetViewAndWorldSpaceModelMatrices( void ) {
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
