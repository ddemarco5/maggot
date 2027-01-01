//////////////////////////////////////////////////////////////////////////////////////
// fdraw_vk.cpp - Canine's shapes and text (fdraw.h, ftext.h), for the Vulkan renderer.
//
// TODO: Nothing is drawn yet (step 5e in docs/PORT_PLAN.md).
//////////////////////////////////////////////////////////////////////////////////////

#include "fdraw.h"

#include "fdata.h"
#include "frenderback.h"
#include "fvk.h"


void frenderback_Draw_Open( void ) {
}

void frenderback_Draw_Close( void ) {
}


void frenderback_Draw_SetCullDir( FDrawCullDir_e nCullDir ) {
}

void frenderback_Draw_EnableClipping( BOOL bEnable ) {
}

void frenderback_Draw_SetTexture( CFTexInst *pTexInst ) {
}

void frenderback_Draw_SetTexCoordXfmMode( FDrawTexCoordXfmMode_e nMode ) {
}

void frenderback_Draw_SetTexCoordXfmMtx( const CFMtx43A *pMtx ) {
}


void frenderback_Draw_Color_SetFunc( FDrawColorFunc_e nFunc ) {
}

void frenderback_Draw_Color_SetMask( BOOL bMaskOffRed, BOOL bMaskOffGreen, BOOL bMaskOffBlue ) {
}

void frenderback_Draw_Color_EnableDither( BOOL bEnable ) {
}

void frenderback_Draw_Alpha_SetTest( FDrawAlphaTest_e nTest, f32 fReference ) {
}

void frenderback_Draw_Alpha_SetBlendOp( FDrawBlendOp_e nBlendOp ) {
}


void frenderback_Draw_Depth_EnableWriting( BOOL bEnable ) {
}

void frenderback_Draw_Depth_SetTest( FDrawDepthTest_e nTest ) {
}

void frenderback_Draw_Depth_SetBiasLevel( u32 nLevel ) {
}

void frenderback_Draw_Stencil_SetMode( FDrawStencilTest_e nTest, u32 nReference, u32 nTestMask, u32 nWriteMask,
									   FDrawStencilOp_e nStencilFailOp, FDrawStencilOp_e nDepthFailOp, FDrawStencilOp_e nDepthPassOp ) {
}


// Every graphics card with Vulkan can do all of these.
BOOL frenderback_Draw_IsColorMaskSupported( BOOL bMaskOffRed, BOOL bMaskOffGreen, BOOL bMaskOffBlue ) {
	return TRUE;
}

BOOL frenderback_Draw_IsStencilModeSupported( FDrawStencilTest_e nTest, FDrawStencilOp_e nStencilFailOp,
											  FDrawStencilOp_e nDepthFailOp, FDrawStencilOp_e nDepthPassOp ) {
	return TRUE;
}


void fdraw_PrimList( FDrawPrimType_e nPrimType, const FDrawVtx_t *paVertices, u32 nVtxCount ) {
	FVK_NOT_DRAWN_YET();
}

void fdraw_IndexedPrimList( FDrawPrimType_e nPrimType, const FDrawVtx_t *paVertices, const u16 *paIndices, u32 nIndexCount ) {
	FVK_NOT_DRAWN_YET();
}


// Lines are always one pixel wide on PC.
void fdraw_SetLineWidth( f32 fWidth ) {
}


// The glow around a light
void fdraw_RenderCorona( const CFMtx43A *pCamera, CFLight *pLight, float fCamDistSq, u32 nFlags, u32 nPhase ) {
	FVK_NOT_DRAWN_YET();
}


extern void ftext_DrawTexturePageCharacters( FDataFntFile_Font_t *pFont, u32 nTexturePageIdx );

// All letters of this frame that are on one texture of a font
void ftext_DrawTexturePageCharacters( FDataFntFile_Font_t *pFont, u32 nTexturePageIdx ) {
	FVK_NOT_DRAWN_YET();
}
