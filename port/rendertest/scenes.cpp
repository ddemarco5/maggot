//////////////////////////////////////////////////////////////////////////////////////
// scenes.cpp - The scenes that rendertest draws.
//
// Each one is about one part of the renderer, so a picture that differs says where to look.
// Most are a grid, with one setting or mesh in each cell.
//
// Nothing here may depend on the time or on random numbers.
//////////////////////////////////////////////////////////////////////////////////////

#include "scenes.h"

#include "fcolor.h"
#include "fdraw.h"
#include "flight.h"
#include "fmath.h"
#include "fmesh.h"
#include "fpsprite.h"
#include "frenderer.h"
#include "fres.h"
#include "fresload.h"
#include "ftex.h"
#include "ftext.h"
#include "fvid.h"
#include "fviewport.h"
#include "fxfm.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define _TEX_SIZE			64			// Of the textures made here
#define _MAX_MESHES			24
#define _CLEAR_CELLS		12

static FViewport_t *_pFlatView;			// In pixels, with 0,0 in the middle of the screen and y up
static FViewport_t *_pDeepView;			// Perspective

static CFTexInst _CheckTex;				// Checkerboard with an opaque and a half transparent colour
static CFTexInst _GradientTex;			// Red from left to right, green from top to bottom, and alpha from corner to corner

static CFMeshInst *_apMeshInst[_MAX_MESHES];
static u32 _nMeshCount;


//////////////////////////////////////////////////////////////////////////////////////
// Helpers

struct Cell_t {
	f32 fX, fY;							// The middle
	f32 fW, fH;							// Without the space around it
};

static Cell_t _GetCell( u32 nIndex, u32 nAcross, u32 nDown ) {
	const f32 fW = (f32)FVid_Mode.nPixelsAcross / (f32)nAcross;
	const f32 fH = (f32)FVid_Mode.nPixelsDown / (f32)nDown;
	Cell_t Cell;
	Cell.fX = ( (f32)( nIndex % nAcross ) + 0.5f ) * fW - 0.5f * (f32)FVid_Mode.nPixelsAcross;
	Cell.fY = 0.5f * (f32)FVid_Mode.nPixelsDown - ( (f32)( nIndex / nAcross ) + 0.5f ) * fH;
	Cell.fW = fW * 0.85f;
	Cell.fH = fH * 0.85f;
	return Cell;
}


static void _BeginFlat( void ) {
	fviewport_SetActive( _pFlatView );
	FXfm_Identity.InitStackWithView();
	frenderer_Push( FRENDERER_DRAW, NULL );
}


static void _BeginDeep( FRenderer_e nRenderer ) {
	fviewport_SetActive( _pDeepView );
	FXfm_Identity.InitStackWithView();
	frenderer_Push( nRenderer, NULL );
}


static void _SetCorner( FDrawVtx_t *pVtx, f32 fX, f32 fY, f32 fZ, const CFColorRGBA &rColor, f32 fS, f32 fT ) {
	pVtx->Pos_MS.Set( fX, fY, fZ );
	pVtx->ColorRGBA = rColor;
	pVtx->ST.Set( fS, fT );
}


// A rectangle with one colour on the left and one on the right. The texture is repeated fTile times.
static void _DrawRect( f32 fX, f32 fY, f32 fW, f32 fH, f32 fZ, const CFColorRGBA &rLeft, const CFColorRGBA &rRight, f32 fTile = 1.0f ) {
	FDrawVtx_t aVtx[4];
	_SetCorner( &aVtx[0], fX - fW * 0.5f, fY + fH * 0.5f, fZ, rLeft, 0.0f, 0.0f );
	_SetCorner( &aVtx[1], fX - fW * 0.5f, fY - fH * 0.5f, fZ, rLeft, 0.0f, fTile );
	_SetCorner( &aVtx[2], fX + fW * 0.5f, fY + fH * 0.5f, fZ, rRight, fTile, 0.0f );
	_SetCorner( &aVtx[3], fX + fW * 0.5f, fY - fH * 0.5f, fZ, rRight, fTile, fTile );
	fdraw_PrimList( FDRAW_PRIMTYPE_TRISTRIP, aVtx, 4 );
}


// Something to draw over: coloured stripes, with an alpha of 1 or a quarter
static void _DrawStripes( const Cell_t &rCell, f32 fZ ) {
	static const CFColorRGBA aColors[4] = {
		CFColorRGBA( 0.9f, 0.2f, 0.1f, 1.0f ), CFColorRGBA( 0.1f, 0.6f, 0.2f, 0.25f ),
		CFColorRGBA( 0.1f, 0.2f, 0.9f, 1.0f ), CFColorRGBA( 0.5f, 0.5f, 0.5f, 0.25f ),
	};
	const f32 fH = rCell.fH * 0.25f;
	for( u32 i = 0; i < 4; i++ ) {
		_DrawRect( rCell.fX, rCell.fY + ( 1.5f - (f32)i ) * fH, rCell.fW, fH, fZ, aColors[i], aColors[i] );
	}
}


static BOOL _MakeTexture( CFTexInst *pTexInst, cchar *pszName, FTexFmt_e nFormat, u32 nLevels, const void *pTexels,
						  u32 nFlags = FTEX_FLAG_NONE, u32 nWidth = _TEX_SIZE, u32 nHeight = _TEX_SIZE ) {
	FTexInfo_t Info;
	fang_MemZero( &Info, sizeof( Info ) );
	strcpy( Info.szName, pszName );
	Info.nTexFmt = nFormat;
	Info.nPalFmt = FTEX_PALFMT_NONE;
	Info.nFlags = (u8)nFlags;
	Info.nLodCount = (u8)nLevels;
	Info.nTexelsAcross = (u16)nWidth;
	Info.nTexelsDown = (u16)nHeight;
	pTexInst->SetToDefaults();
	pTexInst->SetTexDef( ftex_CreateTexture( &Info, pTexels, NULL ) );
	return pTexInst->GetTexDef() != NULL;
}


static u32 _Argb( u32 nA, u32 nR, u32 nG, u32 nB ) {
	return nA << 24 | nR << 16 | nG << 8 | nB;
}


static u32 _GradientTexel( u32 x, u32 y ) {
	return _Argb( ( x + y ) * 2, x * 4, y * 4, 128 );
}


// Writes a texel of a format that isn't compressed, and returns its size.
static u32 _PackTexel( FTexFmt_e nFormat, u32 nArgb, void *pDest ) {
	const u32 nA = nArgb >> 24, nR = ( nArgb >> 16 ) & 255, nG = ( nArgb >> 8 ) & 255, nB = nArgb & 255;
	switch( nFormat ) {
	case FTEX_FMT_A8R8G8B8:
	case FTEX_FMT_X8R8G8B8:
		*(u32 *)pDest = nArgb;
		return 4;
	case FTEX_FMT_A4R4G4B4:
		*(u16 *)pDest = (u16)( nA >> 4 << 12 | nR >> 4 << 8 | nG >> 4 << 4 | nB >> 4 );
		return 2;
	case FTEX_FMT_A1R5G5B5:
	case FTEX_FMT_X1R5G5B5:
		*(u16 *)pDest = (u16)( nA >> 7 << 15 | nR >> 3 << 10 | nG >> 3 << 5 | nB >> 3 );
		return 2;
	default:
		*(u16 *)pDest = (u16)( nR >> 3 << 11 | nG >> 2 << 5 | nB >> 3 );
		return 2;
	}
}


BOOL scenes_Init( void ) {
	__declspec( align( 16 ) ) static u32 anTexels[_TEX_SIZE * _TEX_SIZE];

	_pFlatView = fviewport_Create();
	_pDeepView = fviewport_Create();
	if( !_pFlatView || !_pDeepView ) {
		return FALSE;
	}
	fviewport_InitOrtho3D( _pFlatView, 0.1f, 100.0f );
	fviewport_InitPersp( _pDeepView, FMATH_DEG2RAD( 35.0f ), 0.1f, 1000.0f );

	for( u32 i = 0; i < _TEX_SIZE * _TEX_SIZE; i++ ) {
		const BOOL bOdd = ( ( i % _TEX_SIZE ) / 8 + ( i / _TEX_SIZE ) / 8 ) & 1;
		anTexels[i] = bOdd ? _Argb( 255, 255, 220, 120 ) : _Argb( 128, 40, 80, 160 );
	}
	if( !_MakeTexture( &_CheckTex, "rt_check", FTEX_FMT_A8R8G8B8, 1, anTexels ) ) {
		return FALSE;
	}

	for( u32 i = 0; i < _TEX_SIZE * _TEX_SIZE; i++ ) {
		anTexels[i] = _GradientTexel( i % _TEX_SIZE, i / _TEX_SIZE );
	}
	return _MakeTexture( &_GradientTex, "rt_gradient", FTEX_FMT_A8R8G8B8, 1, anTexels );
}


//////////////////////////////////////////////////////////////////////////////////////
// Scenes that need nothing else

// Every kind of primitive, the three ways to cull, and the two ways to fill
static void _DrawPrimitives( void ) {
	FDrawVtx_t aVtx[8];
	_BeginFlat();

	for( u32 i = 0; i < 12; i++ ) {
		const Cell_t Cell = _GetCell( i, 4, 3 );
		for( u32 k = 0; k < 8; k++ ) {
			// A zigzag from left to right
			const CFColorRGBA Color( ( k & 1 ) ? 1.0f : 0.2f, (f32)k / 7.0f, ( k & 2 ) ? 1.0f : 0.3f, 1.0f );
			_SetCorner( &aVtx[k], Cell.fX + Cell.fW * ( (f32)( k / 2 ) / 3.0f - 0.5f ), Cell.fY + Cell.fH * ( ( k & 1 ) ? -0.4f : 0.4f ), 1.0f, Color, 0.0f, 0.0f );
		}

		switch( i ) {
		case 0: fdraw_PrimList( FDRAW_PRIMTYPE_POINTS, aVtx, 8 ); break;
		case 1: fdraw_PrimList( FDRAW_PRIMTYPE_LINELIST, aVtx, 8 ); break;
		case 2: fdraw_PrimList( FDRAW_PRIMTYPE_LINESTRIP, aVtx, 8 ); break;
		case 3: fdraw_PrimList( FDRAW_PRIMTYPE_TRILIST, aVtx, 6 ); break;
		case 4: fdraw_PrimList( FDRAW_PRIMTYPE_TRISTRIP, aVtx, 8 ); break;
		case 5:
		case 6:
		case 7: {
			// One triangle each way around. Each way to cull shows one or both.
			fdraw_SetCullDir( (FDrawCullDir_e)( FDRAW_CULLDIR_CW + ( i - 5 ) ) );
			fdraw_Triangle( &aVtx[0], &aVtx[1], &aVtx[2] );
			fdraw_Triangle( &aVtx[4], &aVtx[6], &aVtx[5] );
			fdraw_SetCullDir( FDRAW_CULLDIR_NONE );
			break;
		}
		case 8: {
			static const u16 anIndices[6] = { 0, 1, 6, 6, 1, 7 };
			fdraw_IndexedPrimList( FDRAW_PRIMTYPE_TRILIST, aVtx, anIndices, 6 );
			break;
		}
		case 9: {
			FDrawVtx_t aQuad[4] = { aVtx[0], aVtx[1], aVtx[7], aVtx[6] };
			fdraw_PrimList( FDRAW_PRIMTYPE_QUADLIST, aQuad, 4 );
			break;
		}
		case 10:
		case 11:
			frenderer_FillMode_Set( i == 10 ? FRENDERER_FILLMODE_WIREFRAME : FRENDERER_FILLMODE_POINT );
			fdraw_PrimList( FDRAW_PRIMTYPE_TRISTRIP, aVtx, 8 );
			frenderer_FillMode_Set( FRENDERER_FILLMODE_NORMAL );
			break;
		}
	}
	frenderer_Pop();
}


// Each blend operation, from opaque on the left to transparent on the right
static void _DrawBlending( void ) {
	static const FDrawBlendOp_e aOps[12] = {
		FDRAW_BLENDOP_SRC, FDRAW_BLENDOP_DST, FDRAW_BLENDOP_ZERO, FDRAW_BLENDOP_SRC_PLUS_DST,
		FDRAW_BLENDOP_ALPHA_TIMES_SRC, FDRAW_BLENDOP_ALPHA_TIMES_DST,
		FDRAW_BLENDOP_INVALPHA_TIMES_SRC, FDRAW_BLENDOP_INVALPHA_TIMES_DST,
		FDRAW_BLENDOP_ALPHA_TIMES_SRC_PLUS_DST, FDRAW_BLENDOP_ALPHA_TIMES_DST_PLUS_SRC,
		FDRAW_BLENDOP_LERP_WITH_ALPHA_OPAQUE, FDRAW_BLENDOP_LERP_WITH_ALPHA_XPARENT,
	};
	_BeginFlat();
	for( u32 i = 0; i < 12; i++ ) {
		const Cell_t Cell = _GetCell( i, 4, 3 );
		_DrawStripes( Cell, 2.0f );
		fdraw_Alpha_SetBlendOp( aOps[i] );
		_DrawRect( Cell.fX, Cell.fY, Cell.fW * 0.8f, Cell.fH * 0.8f, 1.0f, CFColorRGBA( 1.0f, 0.8f, 0.3f, 1.0f ), CFColorRGBA( 0.3f, 0.8f, 1.0f, 0.0f ) );
		fdraw_Alpha_SetBlendOp( FDRAW_BLENDOP_SRC );
	}
	frenderer_Pop();
}


// Each way to combine the texture with the colour. Blended, so that the alpha shows too. The last
// cell has red and blue masked off.
static void _DrawColorFuncs( void ) {
	_BeginFlat();
	for( u32 i = 0; i < 12; i++ ) {
		const Cell_t Cell = _GetCell( i, 4, 3 );
		const BOOL bMaskCell = ( i == 11 );
		_DrawStripes( Cell, 2.0f );
		fdraw_SetTexture( &_GradientTex );
		fdraw_Color_SetFunc( bMaskCell ? FDRAW_COLORFUNC_DIFFUSETEX_AI : (FDrawColorFunc_e)( FDRAW_COLORFUNC_DECAL_AI + i ) );
		fdraw_Color_SetMask( bMaskCell, FALSE, bMaskCell );
		fdraw_Alpha_SetBlendOp( FDRAW_BLENDOP_LERP_WITH_ALPHA_OPAQUE );
		_DrawRect( Cell.fX, Cell.fY, Cell.fW * 0.8f, Cell.fH * 0.8f, 1.0f, CFColorRGBA( 1.0f, 0.5f, 0.2f, 0.8f ), CFColorRGBA( 0.2f, 0.5f, 1.0f, 0.3f ) );
		fdraw_Alpha_SetBlendOp( FDRAW_BLENDOP_SRC );
		fdraw_Color_SetMask( FALSE, FALSE, FALSE );
		fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECAL_AI );
		fdraw_SetTexture( NULL );
	}
	frenderer_Pop();
}


// The top two rows are the alpha tests, and the bottom two the depth tests. For those, the
// rectangle is in front of two stripes, in one, and behind one.
static void _DrawTests( void ) {
	_BeginFlat();
	for( u32 i = 0; i < 16; i++ ) {
		const Cell_t Cell = _GetCell( i, 4, 4 );
		const CFColorRGBA Left( 1.0f, 1.0f, 0.2f, 1.0f ), Right( 1.0f, 1.0f, 0.2f, 0.0f );

		if( i < 8 ) {
			_DrawStripes( Cell, 2.0f );
			fdraw_Alpha_SetTest( (FDrawAlphaTest_e)( FDRAW_ALPHATEST_ALWAYS + i ), 0.5f );
			_DrawRect( Cell.fX, Cell.fY, Cell.fW * 0.8f, Cell.fH * 0.8f, 1.0f, Left, Right );
			fdraw_Alpha_SetTest( FDRAW_ALPHATEST_ALWAYS, 0.0f );
		} else {
			static const f32 afStripeZ[4] = { 60.0f, 50.0f, 40.0f, 60.0f };
			const f32 fH = Cell.fH * 0.25f;
			for( u32 k = 0; k < 4; k++ ) {
				const CFColorRGBA Stripe( 0.2f * (f32)k, 0.3f, 0.8f - 0.2f * (f32)k, 1.0f );
				_DrawRect( Cell.fX, Cell.fY + ( 1.5f - (f32)k ) * fH, Cell.fW, fH, afStripeZ[k], Stripe, Stripe );
			}
			fdraw_Depth_SetTest( (FDrawDepthTest_e)( FDRAW_DEPTHTEST_ALWAYS + ( i - 8 ) ) );
			_DrawRect( Cell.fX, Cell.fY, Cell.fW * 0.8f, Cell.fH * 0.8f, 50.0f, Left, Right );
			fdraw_Depth_SetTest( FDRAW_DEPTHTEST_CLOSER_OR_EQUAL );
		}
	}
	frenderer_Pop();
}


// Each alpha test on a row of its own. The alpha changes so slowly that it shows where the next of the
// 256 steps begins. The reference is a step in the middle.
static void _DrawAlphaSteps( void ) {
	const f32 fRowH = (f32)FVid_Mode.nPixelsDown / 8.0f;
	_BeginFlat();
	for( u32 i = 0; i < 8; i++ ) {
		const CFColorRGBA Left( 1.0f, 0.9f, 0.2f, 124.0f / 255.0f ), Right( 0.2f, 0.9f, 1.0f, 131.0f / 255.0f );
		fdraw_Alpha_SetTest( (FDrawAlphaTest_e)( FDRAW_ALPHATEST_ALWAYS + i ), 0.5f );
		_DrawRect( 0.0f, ( 3.5f - (f32)i ) * fRowH, (f32)FVid_Mode.nPixelsAcross, fRowH * 0.8f, 1.0f, Left, Right );
	}
	fdraw_Alpha_SetTest( FDRAW_ALPHATEST_ALWAYS, 0.0f );
	frenderer_Pop();
}


// What covers a pixel. Each column is 1/16 of a pixel further to the right and down. From top to bottom:
// a rectangle, a triangle, one as large as a pixel, and lines in five directions and as a box.
static void _DrawEdges( void ) {
	static const f32 aafLines[5][2] = { { 30.0f, 0.0f }, { 0.0f, 30.0f }, { 30.0f, 30.0f }, { 30.0f, -11.0f }, { 7.0f, 30.0f } };
	const CFColorRGBA White( 1.0f, 1.0f, 1.0f, 1.0f ), Blue( 0.2f, 0.4f, 1.0f, 1.0f );
	FDrawVtx_t aVtx[5];

	_BeginFlat();
	for( u32 i = 0; i < 17; i++ ) {
		const f32 fX = -600.0f + 70.0f * (f32)i + (f32)i / 16.0f;
		const f32 fY = 340.0f - (f32)i / 16.0f;
		_DrawRect( fX + 15.0f, fY - 15.0f, 30.0f, 30.0f, 1.0f, White, Blue );

		_SetCorner( &aVtx[0], fX, fY - 60.0f, 1.0f, White, 0.0f, 0.0f );
		_SetCorner( &aVtx[1], fX + 11.0f, fY - 90.0f, 1.0f, Blue, 0.0f, 0.0f );
		_SetCorner( &aVtx[2], fX + 30.0f, fY - 73.0f, 1.0f, White, 0.0f, 0.0f );
		fdraw_PrimList( FDRAW_PRIMTYPE_TRILIST, aVtx, 3 );
		_DrawRect( fX + 0.5f, fY - 120.5f, 1.0f, 1.0f, 1.0f, White, White );

		for( u32 k = 0; k < 5; k++ ) {
			const f32 fTop = fY - 160.0f - 70.0f * (f32)k;
			_SetCorner( &aVtx[0], fX, fTop, 1.0f, White, 0.0f, 0.0f );
			_SetCorner( &aVtx[1], fX + aafLines[k][0], fTop - aafLines[k][1], 1.0f, Blue, 0.0f, 0.0f );
			fdraw_PrimList( FDRAW_PRIMTYPE_LINELIST, aVtx, 2 );
		}

		const f32 fBoxTop = fY - 520.0f;
		_SetCorner( &aVtx[0], fX, fBoxTop, 1.0f, White, 0.0f, 0.0f );
		_SetCorner( &aVtx[1], fX + 30.0f, fBoxTop, 1.0f, Blue, 0.0f, 0.0f );
		_SetCorner( &aVtx[2], fX + 30.0f, fBoxTop - 30.0f, 1.0f, White, 0.0f, 0.0f );
		_SetCorner( &aVtx[3], fX, fBoxTop - 30.0f, 1.0f, Blue, 0.0f, 0.0f );
		aVtx[4] = aVtx[0];
		fdraw_PrimList( FDRAW_PRIMTYPE_LINESTRIP, aVtx, 5 );
	}
	frenderer_Pop();
}


// Shapes without a texture in perspective: crossing walls, one that the front of the view cuts off, one that
// is much larger than the picture, and decals that are only kept in front by their depth bias.
static void _DrawDepthPlain( void ) {
	CFXfm Xfm;

	_BeginDeep( FRENDERER_DRAW );
	for( u32 i = 0; i < 6; i++ ) {
		const CFColorRGBA Left( 0.2f * (f32)i, 0.3f, 1.0f - 0.2f * (f32)i, 1.0f ), Right( 1.0f, 0.2f * (f32)i, 0.3f, 1.0f );
		Xfm.BuildRotationY( (f32)i * FMATH_PI / 6.0f, 0.0f, 0.0f, 9.0f );
		Xfm.PushModel();
		_DrawRect( 0.0f, 0.0f, 6.0f, 4.0f + 0.5f * (f32)i, 0.0f, Left, Right );
		CFXfm::PopModel();
	}

	Xfm.BuildRotationY( FMATH_DEG2RAD( 80.0f ), -1.5f, 0.0f, 0.5f );
	Xfm.PushModel();
	_DrawRect( 0.0f, 0.0f, 12.0f, 1.5f, 0.0f, CFColorRGBA( 1.0f, 1.0f, 0.5f, 1.0f ), CFColorRGBA( 0.0f, 0.5f, 0.5f, 1.0f ) );
	CFXfm::PopModel();

	Xfm.BuildRotationY( FMATH_DEG2RAD( 20.0f ), 0.0f, -100.0f, 400.0f );
	Xfm.PushModel();
	_DrawRect( 0.0f, 0.0f, 5000.0f, 200.0f, 0.0f, CFColorRGBA( 0.1f, 0.1f, 0.3f, 1.0f ), CFColorRGBA( 0.3f, 0.4f, 0.1f, 1.0f ) );
	CFXfm::PopModel();

	Xfm.BuildRotationY( FMATH_DEG2RAD( -50.0f ), 5.0f, 0.0f, 12.0f );
	Xfm.PushModel();
	for( u32 i = 0; i < 4; i++ ) {
		const CFColorRGBA Color( (f32)( i & 1 ), 0.3f * (f32)i, 1.0f - 0.3f * (f32)i, 1.0f );
		fdraw_Depth_SetBiasLevel( i );
		_DrawRect( 0.0f, 0.0f, 5.0f - (f32)i, 5.0f - (f32)i, 0.0f, Color, Color );
	}
	fdraw_Depth_SetBiasLevel( 0 );
	CFXfm::PopModel();
	frenderer_Pop();
}


// Each stencil test, against a stencil of 1, 2 and 3 from left to right. Then each operation, shown
// by what is in the stencil buffer after it.
static void _DrawStencil( void ) {
	_BeginFlat();
	for( u32 i = 0; i < 14; i++ ) {
		const Cell_t Cell = _GetCell( i, 4, 4 );
		const CFColorRGBA Gray( 0.2f, 0.2f, 0.2f, 1.0f );
		for( u32 k = 0; k < 3; k++ ) {
			fdraw_Stencil_SetMode( FDRAW_STENCILTEST_ALWAYS, k + 1, 0xff, 0xff, FDRAW_STENCILOP_KEEP, FDRAW_STENCILOP_KEEP, FDRAW_STENCILOP_REPLACE );
			_DrawRect( Cell.fX + ( (f32)k - 1.0f ) * Cell.fW / 3.0f, Cell.fY, Cell.fW / 3.0f, Cell.fH, 3.0f, Gray, Gray );
		}

		const CFColorRGBA Color( 0.2f, 0.9f, 0.4f, 1.0f );
		if( i < 8 ) {
			fdraw_Stencil_SetMode( (FDrawStencilTest_e)( FDRAW_STENCILTEST_ALWAYS + i ), 2, 0xff, 0, FDRAW_STENCILOP_KEEP, FDRAW_STENCILOP_KEEP, FDRAW_STENCILOP_KEEP );
			_DrawRect( Cell.fX, Cell.fY, Cell.fW * 0.9f, Cell.fH * 0.7f, 2.0f, Color, Color );
		} else {
			fdraw_Stencil_SetMode( FDRAW_STENCILTEST_ALWAYS, 2, 0xff, 0xff, FDRAW_STENCILOP_KEEP, FDRAW_STENCILOP_KEEP, (FDrawStencilOp_e)( FDRAW_STENCILOP_KEEP + ( i - 8 ) ) );
			_DrawRect( Cell.fX, Cell.fY, Cell.fW * 0.9f, Cell.fH * 0.7f, 2.0f, Gray, Gray );
			for( u32 nValue = 0; nValue < 5; nValue++ ) {
				const f32 fBright = 0.3f + 0.15f * (f32)nValue;
				const CFColorRGBA Shown( fBright, 0.1f, 1.0f - fBright, 1.0f );
				fdraw_Stencil_SetMode( FDRAW_STENCILTEST_EQUAL, nValue, 0xff, 0, FDRAW_STENCILOP_KEEP, FDRAW_STENCILOP_KEEP, FDRAW_STENCILOP_KEEP );
				_DrawRect( Cell.fX, Cell.fY, Cell.fW, Cell.fH, 1.0f, Shown, Shown );
			}
		}
	}
	fdraw_Stencil_SetMode( FDRAW_STENCILTEST_ALWAYS, 0, 0, 0, FDRAW_STENCILOP_KEEP, FDRAW_STENCILOP_KEEP, FDRAW_STENCILOP_KEEP );
	frenderer_Pop();
}


static CFTexInst _aFormatTex[6];
static CFTexInst _MipTex;

static BOOL _LoadTextures( void ) {
	__declspec( align( 16 ) ) static u32 anTexels[_TEX_SIZE * _TEX_SIZE * 2];
	static const FTexFmt_e aFormats[6] = {
		FTEX_FMT_X8R8G8B8, FTEX_FMT_A4R4G4B4, FTEX_FMT_A1R5G5B5, FTEX_FMT_X1R5G5B5, FTEX_FMT_R5G6B5, FTEX_FMT_DXT1,
	};

	for( u32 nFormat = 0; nFormat < 6; nFormat++ ) {
		if( aFormats[nFormat] == FTEX_FMT_DXT1 ) {
			// Blocks of 4x4, each with two colours and two between them
			u16 *pnShort = (u16 *)anTexels;
			for( u32 i = 0; i < ( _TEX_SIZE / 4 ) * ( _TEX_SIZE / 4 ); i++ ) {
				const u32 x = i % ( _TEX_SIZE / 4 ), y = i / ( _TEX_SIZE / 4 );
				pnShort[i * 4 + 0] = (u16)( ( 16 + x ) << 11 | ( 63 - y * 2 ) << 5 | 4 );
				pnShort[i * 4 + 1] = (u16)( x << 11 | y << 5 | 31 );
				pnShort[i * 4 + 2] = 0xe4e4;
				pnShort[i * 4 + 3] = 0x1b1b;
			}
		} else {
			u8 *pDest = (u8 *)anTexels;
			for( u32 i = 0; i < _TEX_SIZE * _TEX_SIZE; i++ ) {
				pDest += _PackTexel( aFormats[nFormat], _GradientTexel( i % _TEX_SIZE, i / _TEX_SIZE ), pDest );
			}
		}
		char szName[16];
		sprintf( szName, "rt_format%u", nFormat );
		if( !_MakeTexture( &_aFormatTex[nFormat], szName, aFormats[nFormat], 1, anTexels ) ) {
			return FALSE;
		}
	}

	// Each level in its own colour, so that it shows which one is used
	static const u32 anLevelColors[7] = { 0xffff4040, 0xff40ff40, 0xff4040ff, 0xffffff40, 0xffff40ff, 0xff40ffff, 0xffffffff };
	u32 *pnTexel = anTexels;
	for( u32 nLevel = 0; nLevel < 7; nLevel++ ) {
		const u32 nSize = _TEX_SIZE >> nLevel;
		for( u32 i = 0; i < nSize * nSize; i++ ) {
			const BOOL bOdd = ( ( i % nSize ) * 8 / nSize + ( i / nSize ) * 8 / nSize ) & 1;
			*pnTexel++ = bOdd ? anLevelColors[nLevel] : 0xff202020;
		}
	}
	return _MakeTexture( &_MipTex, "rt_mip", FTEX_FMT_A8R8G8B8, 7, anTexels );
}


// The top two rows are the formats, blended, and wrapping and clamping. The bottom is a floor with
// each kind of filter.
static void _DrawTextures( void ) {
	const CFColorRGBA White( 1.0f, 1.0f, 1.0f, 1.0f );

	_BeginFlat();
	fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECALTEX_AT );
	for( u32 i = 0; i < 10; i++ ) {
		const Cell_t Cell = _GetCell( i, 5, 4 );
		CFTexInst Tex = i < 6 ? _aFormatTex[i] : _GradientTex;
		if( i >= 6 ) {
			Tex.SetFlags( ( ( i & 1 ) ? CFTexInst::FLAG_WRAP_S : 0 ) | ( i >= 8 ? CFTexInst::FLAG_WRAP_T : 0 ) );
		}
		fdraw_Alpha_SetBlendOp( FDRAW_BLENDOP_SRC );
		fdraw_SetTexture( NULL );
		fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECAL_AI );
		_DrawStripes( Cell, 2.0f );
		fdraw_SetTexture( &Tex );
		fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECALTEX_AT );
		fdraw_Alpha_SetBlendOp( FDRAW_BLENDOP_LERP_WITH_ALPHA_OPAQUE );
		_DrawRect( Cell.fX, Cell.fY, Cell.fW * 0.9f, Cell.fH * 0.9f, 1.0f, White, White, i < 6 ? 1.0f : 2.5f );
	}
	frenderer_Pop();

	_BeginDeep( FRENDERER_DRAW );
	fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECALTEX_AI );
	for( u32 i = 0; i < 5; i++ ) {
		static const u32 anFilters[5] = {
			0, CFTexInst::FLAG_MINFILTER_NO_TRILINEAR, CFTexInst::FLAG_MAGFILTER_NO_BILINEAR,
			CFTexInst::FLAG_MINFILTER_NO_BILINEAR | CFTexInst::FLAG_MINFILTER_NO_TRILINEAR, 0,
		};
		CFTexInst Tex = _MipTex;
		Tex.SetFlags( CFTexInst::FLAG_WRAP_S | CFTexInst::FLAG_WRAP_T | anFilters[i] );
		Tex.SetMipmapBias( i == 4 ? 1.5f : 0.0f );
		fdraw_SetTexture( &Tex );

		// A strip of floor that goes away from the camera
		const f32 fX = ( (f32)i - 2.0f ) * 0.5f;
		FDrawVtx_t aVtx[4];
		_SetCorner( &aVtx[0], fX - 0.23f, -1.0f, 2.6f, White, 0.0f, 0.0f );
		_SetCorner( &aVtx[1], fX + 0.23f, -1.0f, 2.6f, White, 1.0f, 0.0f );
		_SetCorner( &aVtx[2], fX * 20.0f - 4.6f, -1.0f, 52.0f, White, 0.0f, 40.0f );
		_SetCorner( &aVtx[3], fX * 20.0f + 4.6f, -1.0f, 52.0f, White, 20.0f, 40.0f );
		fdraw_PrimList( FDRAW_PRIMTYPE_TRISTRIP, aVtx, 4 );
	}
	frenderer_Pop();
}


#define _SHAPES				8

static CFTexInst _aShapeTex[_SHAPES];

// The place of a texel in memory on the Xbox: a bit of x, a bit of y and so on, while both have any.
static u32 _GetSwizzled( u32 x, u32 y, u32 nWidth, u32 nHeight ) {
	u32 nPlace = 0, nBit = 1;
	for( u32 nSide = 1; nSide < nWidth || nSide < nHeight; nSide *= 2 ) {
		if( nSide < nWidth ) {
			nPlace += ( x & nSide ) ? nBit : 0;
			nBit *= 2;
		}
		if( nSide < nHeight ) {
			nPlace += ( y & nSide ) ? nBit : 0;
			nBit *= 2;
		}
	}
	return nPlace;
}


// Blocks of 4x4 texels. Returns their size. In DXT1, every third block has transparent texels.
static u32 _WriteBlocks( FTexFmt_e nFormat, u32 nBlocks, u32 nLevel, u8 *pDest ) {
	const u8 *pStart = pDest;
	for( u32 i = 0; i < nBlocks; i++ ) {
		if( nFormat == FTEX_FMT_DXT3 ) {
			for( u32 k = 0; k < 8; k++ ) {
				*pDest++ = (u8)( 0x10 + k * 0x1c + i );
			}
		} else if( nFormat == FTEX_FMT_DXT5 ) {
			// Six alphas between two others, or four and then 0 and 1
			static const u8 anSteps[6] = { 0x88, 0xc6, 0xfa, 0x77, 0x39, 0x05 };
			*pDest++ = ( i & 1 ) ? 250 : 20;
			*pDest++ = ( i & 1 ) ? 20 : 250;
			for( u32 k = 0; k < 6; k++ ) {
				*pDest++ = anSteps[k];
			}
		}
		const u16 nRed = (u16)( 31 << 11 | ( i % 16 ) << 7 ), nBlue = (u16)( nLevel * 10 << 5 | 31 );
		const BOOL bClear = nFormat == FTEX_FMT_DXT1 && i % 3 == 2;
		*(u16 *)pDest = bClear ? nBlue : nRed;
		*(u16 *)( pDest + 2 ) = bClear ? nRed : nBlue;
		*(u32 *)( pDest + 4 ) = 0x1be4b1c6;
		pDest += 8;
	}
	return (u32)( pDest - pStart );
}


// A texture that has every level. The smaller the level, the less blue it is.
static BOOL _MakeShape( CFTexInst *pTexInst, cchar *pszName, FTexFmt_e nFormat, u32 nFlags, u32 nWidth, u32 nHeight ) {
	__declspec( align( 16 ) ) static u8 anImage[_TEX_SIZE * _TEX_SIZE * 8];
	const BOOL bBlocks = nFormat == FTEX_FMT_DXT1 || nFormat == FTEX_FMT_DXT3 || nFormat == FTEX_FMT_DXT5;
	const u32 nMinSide = bBlocks ? 4 : 1;
	u32 nW = nWidth, nH = nHeight, nLevel = 0;
	u8 *pDest = anImage;

	while( TRUE ) {
		if( bBlocks ) {
			pDest += _WriteBlocks( nFormat, nW * nH / 16, nLevel, pDest );
		} else {
			u32 nBytes = 0;
			for( u32 i = 0; i < nW * nH; i++ ) {
				const u32 x = i % nW, y = i / nW;
				const u32 nArgb = _Argb( 255 - y * 200 / nH, 60 + x * 190 / nW, ( x * 8 / nW + y * 8 / nH ) % 2 * 200, 255 - nLevel * 40 );
				const u32 nPlace = ( nFlags & FTEX_FLAG_LOAD_IN_PLACE ) ? _GetSwizzled( x, y, nW, nH ) : i;
				nBytes = _PackTexel( nFormat, nArgb, pDest + nPlace * ( nFormat <= FTEX_FMT_X8R8G8B8 ? 4 : 2 ) );
			}
			pDest += nW * nH * nBytes;
		}
		nLevel++;
		if( nW == nMinSide && nH == nMinSide ) {
			return _MakeTexture( pTexInst, pszName, nFormat, nLevel, anImage, nFlags, nWidth, nHeight );
		}
		nW = FMATH_MAX( nW / 2, nMinSide );
		nH = FMATH_MAX( nH / 2, nMinSide );
	}
}


static BOOL _LoadShapes( void ) {
	static const struct { FTexFmt_e nFormat; u32 nFlags, nWidth, nHeight; } aShapes[_SHAPES] = {
		{ FTEX_FMT_DXT3, FTEX_FLAG_NONE, 64, 64 },
		{ FTEX_FMT_DXT5, FTEX_FLAG_NONE, 32, 64 },
		{ FTEX_FMT_DXT1, FTEX_FLAG_LOAD_IN_PLACE, 64, 8 },
		{ FTEX_FMT_A1R5G5B5, FTEX_FLAG_NONE, 32, 8 },
		{ FTEX_FMT_A8R8G8B8, FTEX_FLAG_LOAD_IN_PLACE, 64, 64 },
		{ FTEX_FMT_A4R4G4B4, FTEX_FLAG_LOAD_IN_PLACE, 64, 16 },
		{ FTEX_FMT_R5G6B5, FTEX_FLAG_LOAD_IN_PLACE, 8, 64 },
		{ FTEX_FMT_X8R8G8B8, FTEX_FLAG_LOAD_IN_PLACE, 32, 1 },
	};
	for( u32 i = 0; i < _SHAPES; i++ ) {
		char szName[16];
		sprintf( szName, "rt_shape%u", i );
		if( !_MakeShape( &_aShapeTex[i], szName, aShapes[i].nFormat, aShapes[i].nFlags, aShapes[i].nWidth, aShapes[i].nHeight ) ) {
			return FALSE;
		}
	}
	return TRUE;
}


// More formats, and textures that aren't square, or have their texels in the order of the Xbox like the game's
// own. At the top as they are, and at the bottom repeated so often that the smaller levels show.
static void _DrawShapes( void ) {
	const CFColorRGBA White( 1.0f, 1.0f, 1.0f, 1.0f );
	_BeginFlat();
	for( u32 i = 0; i < _SHAPES * 2; i++ ) {
		const Cell_t Cell = _GetCell( i, 4, 4 );
		_DrawStripes( Cell, 2.0f );
		fdraw_SetTexture( &_aShapeTex[i % _SHAPES] );
		fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECALTEX_AT );
		fdraw_Alpha_SetBlendOp( FDRAW_BLENDOP_LERP_WITH_ALPHA_OPAQUE );
		_DrawRect( Cell.fX, Cell.fY, Cell.fW * 0.9f, Cell.fH * 0.9f, 1.0f, White, White, i < _SHAPES ? 1.0f : 18.0f );
		fdraw_Alpha_SetBlendOp( FDRAW_BLENDOP_SRC );
		fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECAL_AI );
		fdraw_SetTexture( NULL );
	}
	frenderer_Pop();
}


// Every kind of filter from left to right, and every row with another bias for the level. In each cell, the
// texture gets smaller from top to bottom.
static void _DrawFilters( void ) {
	static const f32 afBias[4] = { 0.0f, -1.0f, 0.7f, 2.5f };
	const CFColorRGBA White( 1.0f, 1.0f, 1.0f, 1.0f );
	_BeginFlat();
	fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECALTEX_AI );
	for( u32 i = 0; i < 32; i++ ) {
		const Cell_t Cell = _GetCell( i, 8, 4 );
		CFTexInst Tex = _MipTex;
		Tex.SetFlags( CFTexInst::FLAG_WRAP_S | CFTexInst::FLAG_WRAP_T |
					  ( ( i & 1 ) ? CFTexInst::FLAG_MAGFILTER_NO_BILINEAR : 0 ) |
					  ( ( i & 2 ) ? CFTexInst::FLAG_MINFILTER_NO_BILINEAR : 0 ) |
					  ( ( i & 4 ) ? CFTexInst::FLAG_MINFILTER_NO_TRILINEAR : 0 ) );
		Tex.SetMipmapBias( afBias[i / 8] );
		fdraw_SetTexture( &Tex );

		const f32 fLeft = Cell.fX - Cell.fW * 0.5f, fRight = Cell.fX + Cell.fW * 0.5f, fTop = Cell.fY + Cell.fH * 0.5f;
		FDrawVtx_t aVtx[12];
		for( u32 k = 0; k < 12; k++ ) {
			const f32 fRow = (f32)( k / 2 ) / 5.0f;
			_SetCorner( &aVtx[k], ( k & 1 ) ? fRight : fLeft, fTop - fRow * Cell.fH, 1.0f, White, ( k & 1 ) ? 0.5f + 12.0f * fRow * fRow : 0.0f, 0.5f * fRow + 5.0f * fRow * fRow );
		}
		fdraw_PrimList( FDRAW_PRIMTYPE_TRISTRIP, aVtx, 12 );
	}
	frenderer_Pop();
}


// Each way to get the place in the texture, without and with a matrix that moves. Camera space is used
// without normals here, as shapes have none. In the last two cells, the way changes after the texture is set.
static void _DrawTexCoords( void ) {
	static const FDrawTexCoordXfmMode_e aModes[5] = {
		FDRAW_TEXCOORDXFMMODE_NONE, FDRAW_TEXCOORDXFMMODE_MTXONLY, FDRAW_TEXCOORDXFMMODE_CAMSPACE_POS,
		FDRAW_TEXCOORDXFMMODE_CAMSPACE_NORMAL, FDRAW_TEXCOORDXFMMODE_CAMSPACE_REFLECTION,
	};
	const CFColorRGBA White( 1.0f, 1.0f, 1.0f, 1.0f );
	CFXfm Xfm;
	CFMtx43A Mtx;

	_BeginDeep( FRENDERER_DRAW );
	fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECALTEX_AI );
	for( u32 i = 0; i < 12; i++ ) {
		Mtx.Identity();
		if( i >= 5 ) {
			Mtx.m_vX.Set( 0.9f, 0.3f, 0.2f );
			Mtx.m_vY.Set( -0.4f, 0.7f, 0.5f );
			Mtx.m_vZ.Set( 0.15f, 0.35f, 0.6f );
			Mtx.m_vP.Set( 0.23f, 0.41f, 0.7f );
		}
		if( i == 10 ) {
			fdraw_SetTexCoordXfmMode( FDRAW_TEXCOORDXFMMODE_CAMSPACE_POS );
		} else if( i < 10 ) {
			fdraw_SetTexCoordXfmMode( aModes[i % 5] );
		}
		fdraw_SetTexCoordXfmMtx( &Mtx );
		fdraw_SetTexture( NULL );
		fdraw_SetTexture( &_GradientTex );
		if( i >= 10 ) {
			fdraw_SetTexCoordXfmMode( i == 10 ? FDRAW_TEXCOORDXFMMODE_NONE : FDRAW_TEXCOORDXFMMODE_CAMSPACE_POS );
		}

		Xfm.BuildRotationY( 0.1f * (f32)i - 0.5f, ( (f32)( i % 4 ) - 1.5f ) * 3.2f, ( 1.0f - (f32)( i / 4 ) ) * 2.4f, 10.0f );
		Xfm.PushModel();
		_DrawRect( 0.0f, 0.0f, 2.8f, 2.0f, 0.0f, White, White, 1.5f );
		CFXfm::PopModel();
	}
	fdraw_SetTexCoordXfmMode( FDRAW_TEXCOORDXFMMODE_NONE );
	frenderer_Pop();
}


// Each way to combine the texture with the colour, with each way to blend. In the last column there is no texture.
static void _DrawColorSheet( void ) {
	_BeginFlat();
	for( u32 i = 0; i < 13 * FDRAW_COLORFUNC_COUNT; i++ ) {
		const Cell_t Cell = _GetCell( i, 13, FDRAW_COLORFUNC_COUNT );
		const BOOL bNoTexture = i % 13 == 12;
		_DrawStripes( Cell, 2.0f );
		fdraw_SetTexture( bNoTexture ? NULL : &_GradientTex );
		fdraw_Color_SetFunc( (FDrawColorFunc_e)( i / 13 ) );
		fdraw_Alpha_SetBlendOp( bNoTexture ? FDRAW_BLENDOP_LERP_WITH_ALPHA_OPAQUE : (FDrawBlendOp_e)( i % 13 ) );
		_DrawRect( Cell.fX, Cell.fY, Cell.fW * 0.8f, Cell.fH * 0.8f, 1.0f, CFColorRGBA( 1.0f, 0.5f, 0.2f, 0.8f ), CFColorRGBA( 0.2f, 0.5f, 1.0f, 0.3f ) );
		fdraw_Alpha_SetBlendOp( FDRAW_BLENDOP_SRC );
		fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECAL_AI );
		fdraw_SetTexture( NULL );
	}
	frenderer_Pop();
}


// A texture that is drawn and then changed, a few times in one frame. Each cell shows it as it was then.
static CFTexInst _ChangingTex;

static void _FillChanging( u32 *pnTexels, u32 nStep ) {
	for( u32 i = 0; i < _TEX_SIZE * _TEX_SIZE; i++ ) {
		pnTexels[i] = _GradientTexel( i % _TEX_SIZE, i / _TEX_SIZE ) ^ ( nStep * 0x00301c50 );
	}
}

static BOOL _LoadChanging( void ) {
	__declspec( align( 16 ) ) static u32 anTexels[_TEX_SIZE * _TEX_SIZE];
	_FillChanging( anTexels, 0 );
	return _MakeTexture( &_ChangingTex, "rt_changing", FTEX_FMT_A8R8G8B8, 1, anTexels, FTEX_FLAG_DYNAMIC );
}

static void _DrawChanging( void ) {
	__declspec( align( 16 ) ) static u32 anTexels[_TEX_SIZE * _TEX_SIZE];
	const CFColorRGBA White( 1.0f, 1.0f, 1.0f, 1.0f );
	_BeginFlat();
	fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECALTEX_AI );
	fdraw_SetTexture( &_ChangingTex );
	for( u32 i = 0; i < 6; i++ ) {
		const Cell_t Cell = _GetCell( i, 3, 2 );
		_DrawRect( Cell.fX, Cell.fY, Cell.fW, Cell.fH, 1.0f, White, White );
		_FillChanging( anTexels, ( i + 1 ) % 6 );
		ftex_ModifyTexture( _ChangingTex.GetTexDef(), anTexels, NULL );
	}
	frenderer_Pop();
}


// Crossing walls for the depth buffer, a wall that the front of the view cuts off, and decals that
// are only kept in front by their depth bias
static void _DrawDepth( void ) {
	const CFColorRGBA White( 1.0f, 1.0f, 1.0f, 1.0f );
	CFXfm Xfm;

	_BeginDeep( FRENDERER_DRAW );
	fdraw_SetTexture( &_CheckTex );
	fdraw_Color_SetFunc( FDRAW_COLORFUNC_DIFFUSETEX_AI );

	for( u32 i = 0; i < 6; i++ ) {
		const CFColorRGBA Color( 0.4f + 0.1f * (f32)i, 1.0f - 0.1f * (f32)i, 0.7f, 1.0f );
		Xfm.BuildRotationY( (f32)i * FMATH_PI / 6.0f, 0.0f, 0.0f, 9.0f );
		Xfm.PushModel();
		_DrawRect( 0.0f, 0.0f, 6.0f, 4.0f + 0.5f * (f32)i, 0.0f, Color, White, 4.0f );
		CFXfm::PopModel();
	}

	Xfm.BuildRotationY( FMATH_DEG2RAD( 80.0f ), -1.5f, 0.0f, 0.5f );
	Xfm.PushModel();
	_DrawRect( 0.0f, 0.0f, 12.0f, 1.5f, 0.0f, White, White, 6.0f );
	CFXfm::PopModel();

	Xfm.BuildRotationY( FMATH_DEG2RAD( -50.0f ), 5.0f, 0.0f, 12.0f );
	Xfm.PushModel();
	fdraw_SetTexture( NULL );
	fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECAL_AI );
	for( u32 i = 0; i < 4; i++ ) {
		const CFColorRGBA Color( (f32)( i & 1 ), 0.3f * (f32)i, 1.0f - 0.3f * (f32)i, 1.0f );
		fdraw_Depth_SetBiasLevel( i );
		_DrawRect( 0.0f, 0.0f, 5.0f - (f32)i, 5.0f - (f32)i, 0.0f, Color, Color );
	}
	fdraw_Depth_SetBiasLevel( 0 );
	CFXfm::PopModel();
	frenderer_Pop();
}


static FViewport_t *_apClearView[_CLEAR_CELLS];

static BOOL _LoadClears( void ) {
	for( u32 i = 0; i < _CLEAR_CELLS; i++ ) {
		_apClearView[i] = fviewport_Create();
		if( !_apClearView[i] ) {
			return FALSE;
		}
		// Each one covers a part of the one before it.
		fviewport_InitOrtho3D( _apClearView[i], 0.1f, 10.0f, 31 + 97 * i, 17 + 45 * i, 150 + i, 101 );
	}
	return TRUE;
}


// The whole picture, and then parts of it. The colours are between two of the 256 steps.
static void _DrawClears( void ) {
	fviewport_Clear( FVIEWPORT_CLEARFLAG_ALL, 1.0f, 0.0f, 0.0f, 1.0f, 0 );
	fviewport_Clear( FVIEWPORT_CLEARFLAG_ALL, 0.03f, 0.5f, 0.9f, 1.0f, 0 );
	for( u32 i = 0; i < _CLEAR_CELLS; i++ ) {
		const f32 fUnit = (f32)i / (f32)( _CLEAR_CELLS - 1 );
		fviewport_SetActive( _apClearView[i] );
		fviewport_Clear( FVIEWPORT_CLEARFLAG_ALL, fUnit, 0.777f * ( 1.0f - fUnit ), 0.1f + 0.3f * fUnit, 1.0f, 0 );
		fviewport_Clear( FVIEWPORT_CLEARFLAG_DEPTH | FVIEWPORT_CLEARFLAG_STENCIL, 1.0f, 1.0f, 1.0f, 1.0f, 0 );
	}
}


static CFTexInst *_pTargetTex;

// Three crossing walls
static void _DrawIntoTarget( void *pUserData ) {
	CFXfm Xfm;

	fviewport_Clear( FVIEWPORT_CLEARFLAG_ALL, 0.1f, 0.3f, 0.2f, 1.0f, 0 );
	FXfm_Identity.InitStackWithView();
	frenderer_Push( FRENDERER_DRAW, NULL );
	for( u32 i = 0; i < 3; i++ ) {
		const CFColorRGBA Color( i == 0 ? 1.0f : 0.2f, i == 1 ? 1.0f : 0.2f, i == 2 ? 1.0f : 0.2f, 1.0f );
		Xfm.BuildRotationY( (f32)i * FMATH_PI / 3.0f, 0.0f, 0.0f, 5.0f );
		Xfm.PushModel();
		_DrawRect( 0.0f, 0.0f, 4.0f, 3.0f, 0.0f, Color, CFColorRGBA( 1.0f, 1.0f, 1.0f, 1.0f ) );
		CFXfm::PopModel();
	}
	frenderer_Pop();
}


static BOOL _LoadRenderTarget( void ) {
	_pTargetTex = ftex_CreateRenderTarget( 256, 256, FTEX_RENDERTARGET_FMT_C24_A8_D24_S8, "rt_target" );
	return _pTargetTex && ftex_AddRenderTarget( _pTargetTex, _DrawIntoTarget, TRUE, 0 );
}


// The texture that was drawn to, on walls
static void _DrawRenderTarget( void ) {
	const CFColorRGBA White( 1.0f, 1.0f, 1.0f, 1.0f );
	CFXfm Xfm;

	fviewport_SetActive( _pDeepView );
	ftex_HandleRenderTargets();

	_BeginDeep( FRENDERER_DRAW );
	fdraw_SetTexture( _pTargetTex );
	fdraw_Color_SetFunc( FDRAW_COLORFUNC_DECALTEX_AI );
	for( u32 i = 0; i < 3; i++ ) {
		Xfm.BuildRotationY( ( (f32)i - 1.0f ) * 0.9f, ( (f32)i - 1.0f ) * 3.2f, 0.0f, 6.0f );
		Xfm.PushModel();
		_DrawRect( 0.0f, 0.0f, 3.0f, 3.0f, 0.0f, White, White );
		CFXfm::PopModel();
	}
	frenderer_Pop();
}


// Both ways to blend, with a texture and without, and with the size in the world and in pixels
static void _DrawPointSprites( void ) {
	__declspec( align( 16 ) ) static FPSprite_t aSprites[64];
	static CFPSpriteGroup Group;

	_BeginDeep( FRENDERER_DRAW );
	_DrawRect( 0.0f, 0.0f, 30.0f, 6.0f, 14.0f, CFColorRGBA( 0.1f, 0.1f, 0.4f, 1.0f ), CFColorRGBA( 0.4f, 0.4f, 0.1f, 1.0f ) );
	frenderer_Pop();

	_BeginDeep( FRENDERER_PSPRITE );
	for( u32 i = 0; i < 8; i++ ) {
		const BOOL bPixels = i >= 4;
		for( u32 k = 0; k < 64; k++ ) {
			const f32 fAngle = (f32)k * 0.5f;
			const f32 fRadius = 0.02f * (f32)k;
			aSprites[k].Point_MS.Set( fRadius * fmath_Cos( fAngle ), fRadius * fmath_Sin( fAngle ), 0.03f * (f32)k );
			aSprites[k].fDim_MS = bPixels ? 6.0f + 0.25f * (f32)k : 0.1f + 0.005f * (f32)k;
			aSprites[k].ColorRGBA.Set( (f32)( k % 3 ) * 0.5f, (f32)k / 63.0f, 1.0f - (f32)k / 63.0f, 0.5f );
		}
		Group.m_Xfm.BuildTranslation( ( (f32)( i % 4 ) - 1.5f ) * 2.9f, bPixels ? -1.5f : 1.5f, 8.0f );
		Group.m_fCullDist = FMATH_MAX_FLOAT;
		Group.m_nPSFlags = bPixels ? FPSPRITE_FLAG_SIZE_IN_PIXELS : FPSPRITE_FLAG_NONE;
		Group.m_nBlend = ( i & 1 ) ? FPSPRITE_BLEND_ADD : FPSPRITE_BLEND_MODULATE;
		Group.m_TexInst.SetToDefaults();
		if( i & 2 ) {
			Group.m_TexInst = _GradientTex;
		}
		Group.m_nMaxCount = Group.m_nRenderCount = 64;
		Group.m_nRenderStartIndex = 0;
		Group.m_pBase = aSprites;
		Group.ComputeBoundingSphere();
		Group.Render( FALSE );
	}
	frenderer_Pop();
}


//////////////////////////////////////////////////////////////////////////////////////
// Scenes with retail data

// The glow around lights: near and far, small, fading, in the size of the level, and with textures. The distance
// is only what the light is told. All of them are at the same place in depth, so that they fit in the grid.
static void _DrawGlows( void ) {
	enum { _DEFAULT, _GRADIENT, _CHECK, _EMPTY };
	static const struct { f32 fDistance, fScale, fFade; u32 nFlags; f32 fDeltaScale; u32 nTexture; BOOL bHidden; } aGlows[] = {
		// The default texture, from near to far. The last one is too far away
		{ 20.0f, 1.0f, 1.0f, 0, 1.0f, _DEFAULT, FALSE },
		{ 50.0f, 1.0f, 1.0f, 0, 1.0f, _DEFAULT, FALSE },
		{ 90.0f, 1.0f, 1.0f, 0, 1.0f, _DEFAULT, FALSE },
		{ 148.0f, 1.0f, 1.0f, 0, 1.0f, _DEFAULT, FALSE },
		{ 170.0f, 1.0f, 1.0f, 0, 1.0f, _DEFAULT, FALSE },
		{ 110.0f, 0.5f, 1.0f, 0, 1.0f, _DEFAULT, FALSE },

		// Fading in, hidden and fading out, hidden, and with a size in the level
		{ 110.0f, 1.0f, 0.2f, 0, 1.0f, _DEFAULT, FALSE },
		{ 110.0f, 1.0f, 0.6f, 0, 1.0f, _DEFAULT, TRUE },
		{ 110.0f, 1.0f, 0.0f, 0, 1.0f, _DEFAULT, TRUE },
		{ 20.0f, 6.0f, 1.0f, FLIGHT_FLAG_CORONA_WORLDSPACE, 0.0f, _DEFAULT, FALSE },
		{ 60.0f, 4.0f, 1.0f, FLIGHT_FLAG_CORONA_WORLDSPACE, 0.4f, _DEFAULT, FALSE },
		{ 100.0f, 1.0f, 1.0f, FLIGHT_FLAG_CORONA_WORLDSPACE, 1.0f, _DEFAULT, FALSE },

		// Textures. Two lights with the same one must not have a light with the default one between them: Direct3D
		// would draw the second with the default one too. That is the original game's mistake, and the game has no such lights.
		{ 110.0f, 1.0f, 1.0f, 0, 1.0f, _DEFAULT, FALSE },
		{ 110.0f, 1.0f, 1.0f, 0, 1.0f, _GRADIENT, FALSE },
		{ 110.0f, 1.0f, 1.0f, 0, 1.0f, _GRADIENT, FALSE },
		{ 110.0f, 1.0f, 1.0f, 0, 1.0f, _CHECK, FALSE },
		{ 110.0f, 1.0f, 1.0f, 0, 1.0f, _EMPTY, FALSE },
		{ 110.0f, 1.0f, 1.0f, 0, 1.0f, _DEFAULT, FALSE },
	};
	const f32 fZ = 100.0f;
	const f32 fUnitsPerPixel = 2.0f * fZ * (f32)tan( _pDeepView->fHalfFOVY ) / (f32)FVid_Mode.nPixelsDown;
	CFTexInst EmptyTex;
	CFTexInst *const apTextures[4] = { NULL, &_GradientTex, &_CheckTex, &EmptyTex };

	_BeginFlat();
	_DrawStripes( _GetCell( 0, 1, 1 ), 2.0f );
	frenderer_Pop();

	_BeginDeep( FRENDERER_DRAW );
	for( u32 i = 0; i < sizeof( aGlows ) / sizeof( aGlows[0] ); i++ ) {
		const Cell_t Cell = _GetCell( i, 6, 3 );
		CFLight Light;
		Light.InitOmniLight( Cell.fX * fUnitsPerPixel, Cell.fY * fUnitsPerPixel, fZ, 10.0f );
		Light.SetColor( 1.0f, 0.8f, 0.5f );
		Light.SetIntensity( 0.9f );
		Light.m_nFlags |= FLIGHT_FLAG_ENABLE | FLIGHT_FLAG_CORONA | aGlows[i].nFlags;
		Light.m_fCoronaScale = aGlows[i].fScale;
		Light.m_fDeltaScale = aGlows[i].fDeltaScale;
		Light.m_fFade = aGlows[i].fFade;
		Light.m_pCoronaTex = apTextures[aGlows[i].nTexture];

		// Here is no level to look for something in the way. It is never this light's turn, and so it stays as it is:
		// 0x40 is for a light that can be seen.
		Light.m_nRayCastPhase = aGlows[i].bHidden ? 1 : 0x41;
		Light.RenderCorona( &CFMtx43A::m_IdentityMtx, aGlows[i].fDistance * aGlows[i].fDistance, 0 );

		// A light deletes its texture.
		Light.m_pCoronaTex = NULL;
	}
	frenderer_Pop();
}


static BOOL _LoadText( void ) {
	return ftext_IsFontLoaded( "tfharialw$" ) || ftext_Load( '1', "tfharialw$" ) != FTEXT_ERROR;
}


static void _DrawText( void ) {
	// On black, some wrong ways to blend would look right.
	_BeginFlat();
	_DrawStripes( _GetCell( 0, 1, 1 ), 2.0f );
	frenderer_Pop();

	ftext_Printf( 0.05f, 0.05f, "~f1~C99999999~w0~aL~s1.00The quick brown fox jumps over the lazy dog. 0123456789" );
	ftext_Printf( 0.05f, 0.12f, "~f1~C99200099~w0~aL~s2.00Twice the size" );
	ftext_Printf( 0.05f, 0.22f, "~f1~C20992050~w0~aL~s1.50Half transparent" );
	ftext_Printf( 0.05f, 0.30f, "~f1~C99990099~w1~aL~s1.00Fixed width iiiWWW" );
	ftext_Printf( 0.05f, 0.36f, "~f1~C00999999~w0~i1~aL~s1.50Italic" );
	ftext_Printf( 0.50f, 0.45f, "~f1~C99999999~w0~aC~s0.70In the middle, and small" );
}


// Loads meshes, and puts them in a grid, each as large as its cell.
static BOOL _LoadMeshes( cchar *const *ppszNames, u32 nCount, u32 nAcross, u32 nDown ) {
	const f32 fDistance = 20.0f;
	const f32 fHalfW = fDistance * (f32)tan( _pDeepView->fHalfFOVX );
	const f32 fHalfH = fDistance * (f32)tan( _pDeepView->fHalfFOVY );

	FASSERT( nCount <= _MAX_MESHES );
	_nMeshCount = 0;
	for( u32 i = 0; i < nCount; i++ ) {
		FMesh_t *pMesh = (FMesh_t *)fresload_Load( FMESH_RESTYPE, ppszNames[i] );
		CFMeshInst *pInst = pMesh ? fnew CFMeshInst : NULL;
		if( !pInst ) {
			DEVPRINTF( "rendertest: Can't load the mesh '%s'.\n", ppszNames[i] );
			return FALSE;
		}

		const Cell_t Cell = _GetCell( i, nAcross, nDown );
		const f32 fCellRadius = 0.5f * FMATH_MIN( Cell.fW, Cell.fH ) * 2.0f * fHalfH / (f32)FVid_Mode.nPixelsDown;
		const f32 fScale = fCellRadius / pMesh->BoundSphere_MS.m_fRadius;

		FMeshInit_t Init;
		Init.pMesh = pMesh;
		Init.nFlags = FMESHINST_FLAG_NONE;
		Init.fCullDist = FMATH_MAX_FLOAT;
		Init.Mtx.Identity();
		pInst->Init( &Init );

		// Turned a bit, with the middle of the mesh in the middle of the cell
		CFMtx43A Mtx;
		Mtx.SetRotationYXZ( FMATH_DEG2RAD( 145.0f ), FMATH_DEG2RAD( -20.0f ), 0.0f );
		CFVec3A Middle;
		Middle.Set( pMesh->BoundSphere_MS.m_Pos );
		Middle.Mul( fScale );
		Mtx.MulDir( Middle );
		Mtx.m_vPos.Set( Cell.fX / ( 0.5f * (f32)FVid_Mode.nPixelsAcross ) * fHalfW - Middle.x,
						Cell.fY / ( 0.5f * (f32)FVid_Mode.nPixelsDown ) * fHalfH - Middle.y, fDistance - Middle.z );
		pInst->m_Xfm.BuildFromMtx( Mtx, fScale );
		_apMeshInst[_nMeshCount++] = pInst;
	}
	return TRUE;
}


static void _DrawMesh( CFMeshInst *pInst, CFLight *paLights, u32 nLights ) {
	CFSphere Sphere_WS;
	pInst->m_Xfm.TransformSphereF( Sphere_WS, pInst->m_BoundSphere_MS );
	pInst->ResetLightList();
	for( u32 i = 0; i < nLights; i++ ) {
		pInst->ConsiderLightForRender( &paLights[i], &Sphere_WS );
	}
	pInst->Draw( FVIEWPORT_PLANESMASK_ALL );
}


static void _DrawMeshes( void ) {
	static CFLight aLights[2];
	aLights[0].InitDirLight( 0.5f, -0.7f, 0.6f );
	aLights[0].SetColor( 1.0f, 0.95f, 0.8f );
	aLights[0].SetIntensity( 1.0f );
	aLights[1].InitOmniLight( -6.0f, 4.0f, 12.0f, 20.0f );
	aLights[1].SetColor( 0.2f, 0.4f, 1.0f );
	aLights[1].SetIntensity( 1.0f );

	_BeginDeep( FRENDERER_DRAW );
	_DrawRect( 0.0f, 0.0f, 80.0f, 50.0f, 40.0f, CFColorRGBA( 0.15f, 0.15f, 0.2f, 1.0f ), CFColorRGBA( 0.35f, 0.3f, 0.25f, 1.0f ) );
	frenderer_Pop();

	_BeginDeep( FRENDERER_MESH );
	fmesh_Ambient_Set( 1.0f, 1.0f, 1.0f, 0.2f );
	for( u32 i = 0; i < _nMeshCount; i++ ) {
		_DrawMesh( _apMeshInst[i], aLights, 2 );
	}
	frenderer_Pop();
}


// Opaque and cut out surface shaders. Each mesh is the first with a shader that the ones before it
// don't have.
static BOOL _LoadOpaqueMeshes( void ) {
	static cchar *const apszNames[] = {
		"barrel_fan", "chipswitch", "d_chunk01", "gocc_rckt01", "gcdshhhhh00", "gecr_dtank2",
		"gess_elifta", "gess_rail01", "gocf_gurn01", "gocr_xtankd", "gom_rack_00", "gecr_dsign",
		"gom_bannr00", "gesswal16_e", "grmtgun_001", "grdggltch00", "gorrconct01", "gom_bomb_00",
	};
	return _LoadMeshes( apszNames, sizeof( apszNames ) / sizeof( apszNames[0] ), 6, 3 );
}


// Transparent and glowing ones
//
// TODO: Add scenes for the liquids, for step 5n in docs/PORT_PLAN.md. They need a liquid volume, which so
// far only a level has. Without one, a mesh with a liquid shader crashes.
static BOOL _LoadOtherMeshes( void ) {
	static cchar *const apszNames[] = {
		"gesswal32_a", "gf_buddy", "gedt_jmp1", "gormbridge", "gess_beamsa", "goshclm01a",
		"gocff_mhead", "gfmp_dsign2", "gfh_box07", "gf_bat", "gf_scope", "gobc_box",
	};
	return _LoadMeshes( apszNames, sizeof( apszNames ) / sizeof( apszNames[0] ), 4, 3 );
}


static BOOL _LoadLitMeshes( void ) {
	static cchar *const apszNames[] = {
		"grdggltch00", "grdggltch00", "grdggltch00", "grdggltch00", "grdggltch00", "grdggltch00", "grdggltch00", "grdggltch00",
	};
	return _LoadMeshes( apszNames, sizeof( apszNames ) / sizeof( apszNames[0] ), 4, 2 );
}


// The same mesh with only ambient light, each kind of light, and then 2, 4 and 6 lights. The last
// one has a light per pixel.
static void _DrawLights( void ) {
	// Each mesh has its own, because the engine only works out where a light is once per frame
	static CFLight aaLights[8][6];

	FASSERT( _nMeshCount <= 8 );
	_BeginDeep( FRENDERER_MESH );
	for( u32 i = 0; i < _nMeshCount; i++ ) {
		CFLight *aLights = aaLights[i];
		const CFVec3A &rPos = _apMeshInst[i]->m_Xfm.m_MtxF.m_vPos;
		u32 nLights = 1;

		aLights[0].InitDirLight( 0.5f, -0.5f, 0.7f );
		switch( i ) {
		case 0: nLights = 0; break;
		case 2: aLights[0].InitOmniLight( rPos.x + 3.0f, rPos.y + 4.0f, rPos.z - 5.0f, 12.0f ); break;
		case 3: aLights[0].InitSpotLight( rPos.x, rPos.y + 3.0f, rPos.z - 10.0f, 30.0f, 0.0f, 0.0f, 1.0f, FMATH_DEG2RAD( 15.0f ), FMATH_DEG2RAD( 30.0f ) ); break;
		case 4: nLights = 2; break;
		case 5: nLights = 4; break;
		case 6: nLights = 6; break;
		case 7: aLights[0].m_nFlags |= FLIGHT_FLAG_PER_PIXEL; _apMeshInst[i]->m_nFlags |= FMESHINST_FLAG_LIGHT_PER_PIXEL; break;
		}
		aLights[0].SetColor( 1.0f, 0.9f, 0.7f );
		aLights[0].SetIntensity( 0.8f );
		for( u32 k = 1; k < 6; k++ ) {
			const f32 fAngle = (f32)k * FMATH_2PI / 5.0f;
			aLights[k].InitOmniLight( rPos.x + 5.0f * fmath_Cos( fAngle ), rPos.y + 3.0f + 5.0f * fmath_Sin( fAngle ), rPos.z - 4.0f, 12.0f );
			aLights[k].SetColor( ( k & 1 ) ? 1.0f : 0.1f, ( k & 2 ) ? 1.0f : 0.1f, ( k & 4 ) ? 1.0f : 0.1f );
			aLights[k].SetIntensity( 0.8f );
		}

		fmesh_Ambient_Set( 1.0f, 1.0f, 1.0f, i == 0 ? 0.6f : 0.1f );
		_DrawMesh( _apMeshInst[i], aLights, nLights );
	}
	frenderer_Pop();
}


//////////////////////////////////////////////////////////////////////////////////////

const Scene_t Scenes_aScenes[] = {
	{ "primitives",		FALSE,	NULL,				_DrawPrimitives },
	{ "blending",		FALSE,	NULL,				_DrawBlending },
	{ "colorfuncs",		FALSE,	NULL,				_DrawColorFuncs },
	{ "tests",			FALSE,	NULL,				_DrawTests },
	{ "alphasteps",		FALSE,	NULL,				_DrawAlphaSteps },
	{ "edges",			FALSE,	NULL,				_DrawEdges },
	{ "depthplain",		FALSE,	NULL,				_DrawDepthPlain },
	{ "stencil",		FALSE,	NULL,				_DrawStencil },
	{ "textures",		FALSE,	_LoadTextures,		_DrawTextures },
	{ "texshapes",		FALSE,	_LoadShapes,		_DrawShapes },
	{ "filters",		FALSE,	_LoadTextures,		_DrawFilters },
	{ "texcoords",		FALSE,	NULL,				_DrawTexCoords },
	{ "colorsheet",		FALSE,	NULL,				_DrawColorSheet },
	{ "texchanges",		FALSE,	_LoadChanging,		_DrawChanging },
	{ "depth",			FALSE,	NULL,				_DrawDepth },
	{ "clears",			FALSE,	_LoadClears,		_DrawClears },
	{ "rendertarget",	FALSE,	_LoadRenderTarget,	_DrawRenderTarget },
	{ "pointsprites",	FALSE,	NULL,				_DrawPointSprites },
	{ "glows",			FALSE,	NULL,				_DrawGlows },
	{ "text",			TRUE,	_LoadText,			_DrawText },
	{ "meshes",			TRUE,	_LoadOpaqueMeshes,	_DrawMeshes },
	{ "meshes_blended",	TRUE,	_LoadOtherMeshes,	_DrawMeshes },
	{ "lights",			TRUE,	_LoadLitMeshes,		_DrawLights },
};

const u32 Scenes_nCount = sizeof( Scenes_aScenes ) / sizeof( Scenes_aScenes[0] );
