//////////////////////////////////////////////////////////////////////////////////////
// frenderback.h - What the engine's shared code needs from a renderer, apart from the
// functions that have a header of their own (fdraw.h, fmesh.h, ftex.h and so on).
//
// Each renderer defines all of these. For Direct3D 9 they are in Lib/Fang2/dx/.
// There must be nothing in here that only one graphics API has.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FRENDERBACK_H_
#define _FRENDERBACK_H_ 1

#include "fang.h"
#include "fdraw.h"


// Starts and stops the modules that only the renderer knows, and fsh and fpsprite, which are
// in the renderer too. fmodules.cpp starts fvid and ftex itself, because it needs them sooner.
extern BOOL frenderback_ModuleStartup( void );
extern void frenderback_ModuleShutdown( void );

// "dx9" or "vulkan", as in the setting that picks the renderer
extern cchar *frenderback_GetName( void );

// Why this PC can't use the renderer, in a few sentences for the player, or NULL if it can. This
// can be called before the engine has started.
extern cchar *frenderback_GetProblem( void );

// Puts the graphics card in a known state, whatever was being drawn. For the crash screen.
extern void frenderback_ResetState( void );


// The states of fdraw. Fdraw.cpp remembers them, and only calls these when one changes.
// The values mean the same as for the function in fdraw.h with the same name.
// _Open is called before fdraw is used, and _Close when something else draws.
extern void frenderback_Draw_Open( void );
extern void frenderback_Draw_Close( void );

extern void frenderback_Draw_SetCullDir( FDrawCullDir_e nCullDir );
extern void frenderback_Draw_EnableClipping( BOOL bEnable );
extern void frenderback_Draw_SetTexture( CFTexInst *pTexInst );
extern void frenderback_Draw_SetTexCoordXfmMode( FDrawTexCoordXfmMode_e nMode );
extern void frenderback_Draw_SetTexCoordXfmMtx( const CFMtx43A *pMtx );

extern void frenderback_Draw_Color_SetFunc( FDrawColorFunc_e nFunc );
extern void frenderback_Draw_Color_SetMask( BOOL bMaskOffRed, BOOL bMaskOffGreen, BOOL bMaskOffBlue );
extern void frenderback_Draw_Color_EnableDither( BOOL bEnable );
extern void frenderback_Draw_Alpha_SetTest( FDrawAlphaTest_e nTest, f32 fReference );
extern void frenderback_Draw_Alpha_SetBlendOp( FDrawBlendOp_e nBlendOp );

extern void frenderback_Draw_Depth_EnableWriting( BOOL bEnable );
extern void frenderback_Draw_Depth_SetTest( FDrawDepthTest_e nTest );
extern void frenderback_Draw_Depth_SetBiasLevel( u32 nLevel );
extern void frenderback_Draw_Stencil_SetMode( FDrawStencilTest_e nTest, u32 nReference, u32 nTestMask, u32 nWriteMask,
											  FDrawStencilOp_e nStencilFailOp, FDrawStencilOp_e nDepthFailOp, FDrawStencilOp_e nDepthPassOp );

// Whether the graphics card can do it
extern BOOL frenderback_Draw_IsColorMaskSupported( BOOL bMaskOffRed, BOOL bMaskOffGreen, BOOL bMaskOffBlue );
extern BOOL frenderback_Draw_IsStencilModeSupported( FDrawStencilTest_e nTest, FDrawStencilOp_e nStencilFailOp,
													 FDrawStencilOp_e nDepthFailOp, FDrawStencilOp_e nDepthPassOp );


// For fRenderSort.cpp, which draws the level and everything in it.

// Takes the camera from FXfm_pView, and the mirror if there is one.
extern void frenderback_UpdateView( void );

// A renderer may remember what it set last, to not set it again. These make it forget, so
// that the next one is set in any case.
extern void frenderback_ForgetTextures( void );
extern void frenderback_ForgetVertexBuffer( void );

#endif
