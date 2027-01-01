//////////////////////////////////////////////////////////////////////////////////////
// fdraw_vk.cpp - Canine's shapes and text (fdraw.h, ftext.h), for the Vulkan renderer.
//
// The states are only remembered when they are set, and given to the card with each shape.
//
// The engine's fog (frenderer_Fog_Enable) is not for these. The original game never turned it on in Direct3D.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdraw.h"

#include "fdata.h"
#include "frenderback.h"
#include "frenderer.h"
#include "ftext.h"
#include "fvid.h"
#include "fviewport.h"
#include "fvk_draw.h"
#include "fvk_frame.h"
#include "fvk_memory.h"
#include "fvk_pipeline.h"
#include "fvk_texture.h"
#include "fxfm.h"


namespace {

// In depth, which is from 0 to 1, for each level. Towards the camera. The same as in Direct3D 9
constexpr f32 _DEPTH_PER_BIAS_LEVEL = -0.000005f;
constexpr u32 _MAX_BIAS_LEVEL = 16;

constexpr VkColorComponentFlags _ALL_COLORS = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
											  VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
constexpr VkShaderStageFlags _CONSTANT_STAGES = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

// The same as in the shaders, fdraw.vert and fdraw.frag
struct Constants_t {
	f32 aafToPicture[4][4];
	f32 fDepthBias;
	u32 nAlphaReference;
	FVkTexture_t Texture;
};
static_assert( sizeof( Constants_t ) <= FVK_MAX_CONSTANT_BYTES );

// What is turned into the place in the texture
enum class Coords_e {
	ST,							// Of the vertex
	CAMSPACE_NORMAL,
	CAMSPACE_POS,
	CAMSPACE_REFLECTION
};

struct State_t {
	VkCullModeFlags nCull;
	CFTexInst Texture;
	Coords_e nCoords;
	bool bCoordMtx;				// Whether CoordMtx is used
	CFMtx43A CoordMtx;
	FDrawColorFunc_e nColorFunc;
	VkColorComponentFlags nColorMask;
	FDrawAlphaTest_e nAlphaTest;
	u32 nAlphaReference;
	FDrawBlendOp_e nBlendOp;
	bool bDepthWrite;
	VkCompareOp nDepthTest;
	f32 fDepthBias;
	bool bStencil;
	VkStencilOpState Stencil;
};
State_t _State;

// Used from the next frenderback_Draw_SetTexture on. That is how it always was, and the game may need it.
Coords_e _nNextCoords;


struct Blend_t {
	VkBlendFactor nSrc, nDst;
};

Blend_t _GetBlend( FDrawBlendOp_e nBlendOp ) {
	constexpr VkBlendFactor _0 = VK_BLEND_FACTOR_ZERO;
	constexpr VkBlendFactor _1 = VK_BLEND_FACTOR_ONE;
	constexpr VkBlendFactor _A = VK_BLEND_FACTOR_SRC_ALPHA;
	constexpr VkBlendFactor _INV_A = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	switch( nBlendOp ) {
	case FDRAW_BLENDOP_DST:							return { _0, _1 };
	case FDRAW_BLENDOP_ZERO:						return { _0, _0 };
	case FDRAW_BLENDOP_SRC_PLUS_DST:				return { _1, _1 };
	case FDRAW_BLENDOP_ALPHA_TIMES_SRC:				return { _A, _0 };
	case FDRAW_BLENDOP_ALPHA_TIMES_DST:				return { _0, _A };
	case FDRAW_BLENDOP_INVALPHA_TIMES_SRC:			return { _INV_A, _0 };
	case FDRAW_BLENDOP_INVALPHA_TIMES_DST:			return { _0, _INV_A };
	case FDRAW_BLENDOP_ALPHA_TIMES_SRC_PLUS_DST:	return { _A, _1 };
	case FDRAW_BLENDOP_ALPHA_TIMES_DST_PLUS_SRC:	return { _1, _A };
	case FDRAW_BLENDOP_LERP_WITH_ALPHA_OPAQUE:		return { _A, _INV_A };
	case FDRAW_BLENDOP_LERP_WITH_ALPHA_XPARENT:		return { _INV_A, _A };
	default:										return { _1, _0 };
	}
}


VkCompareOp _GetCompare( FDrawDepthTest_e nTest ) {
	switch( nTest ) {
	case FDRAW_DEPTHTEST_NEVER:				return VK_COMPARE_OP_NEVER;
	case FDRAW_DEPTHTEST_CLOSER:			return VK_COMPARE_OP_LESS;
	case FDRAW_DEPTHTEST_CLOSER_OR_EQUAL:	return VK_COMPARE_OP_LESS_OR_EQUAL;
	case FDRAW_DEPTHTEST_EQUAL:				return VK_COMPARE_OP_EQUAL;
	case FDRAW_DEPTHTEST_NOTEQUAL:			return VK_COMPARE_OP_NOT_EQUAL;
	case FDRAW_DEPTHTEST_FARTHER:			return VK_COMPARE_OP_GREATER;
	case FDRAW_DEPTHTEST_FARTHER_OR_EQUAL:	return VK_COMPARE_OP_GREATER_OR_EQUAL;
	default:								return VK_COMPARE_OP_ALWAYS;
	}
}

VkCompareOp _GetCompare( FDrawStencilTest_e nTest ) {
	switch( nTest ) {
	case FDRAW_STENCILTEST_NEVER:		return VK_COMPARE_OP_NEVER;
	case FDRAW_STENCILTEST_LESS:		return VK_COMPARE_OP_LESS;
	case FDRAW_STENCILTEST_LEQUAL:		return VK_COMPARE_OP_LESS_OR_EQUAL;
	case FDRAW_STENCILTEST_EQUAL:		return VK_COMPARE_OP_EQUAL;
	case FDRAW_STENCILTEST_NOTEQUAL:	return VK_COMPARE_OP_NOT_EQUAL;
	case FDRAW_STENCILTEST_GEQUAL:		return VK_COMPARE_OP_GREATER_OR_EQUAL;
	case FDRAW_STENCILTEST_GREATER:		return VK_COMPARE_OP_GREATER;
	default:							return VK_COMPARE_OP_ALWAYS;
	}
}

VkStencilOp _GetStencilOp( FDrawStencilOp_e nOp ) {
	switch( nOp ) {
	case FDRAW_STENCILOP_ZERO:			return VK_STENCIL_OP_ZERO;
	case FDRAW_STENCILOP_REPLACE:		return VK_STENCIL_OP_REPLACE;
	case FDRAW_STENCILOP_INC_CLAMP:		return VK_STENCIL_OP_INCREMENT_AND_CLAMP;
	case FDRAW_STENCILOP_DEC_CLAMP:		return VK_STENCIL_OP_DECREMENT_AND_CLAMP;
	case FDRAW_STENCILOP_INVERT:		return VK_STENCIL_OP_INVERT;
	default:							return VK_STENCIL_OP_KEEP;
	}
}


VkPrimitiveTopology _GetTopology( FDrawPrimType_e nPrimType ) {
	switch( nPrimType ) {
	case FDRAW_PRIMTYPE_POINTS:		return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
	case FDRAW_PRIMTYPE_LINELIST:	return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
	case FDRAW_PRIMTYPE_LINESTRIP:	return VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;
	case FDRAW_PRIMTYPE_TRISTRIP:	return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
	default:						return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;		// Quads too. See _CopyVertices
	}
}

// The one of the three kinds that a pipeline needs to know
VkPrimitiveTopology _GetTopologyKind( VkPrimitiveTopology nTopology ) {
	switch( nTopology ) {
	case VK_PRIMITIVE_TOPOLOGY_POINT_LIST:	return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
	case VK_PRIMITIVE_TOPOLOGY_LINE_LIST:
	case VK_PRIMITIVE_TOPOLOGY_LINE_STRIP:	return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
	default:								return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
	}
}

VkPolygonMode _GetFill( void ) {
	switch( frenderer_FillMode_Get() ) {
	case FRENDERER_FILLMODE_WIREFRAME:	return VK_POLYGON_MODE_LINE;
	case FRENDERER_FILLMODE_POINT:		return VK_POLYGON_MODE_POINT;
	default:							return VK_POLYGON_MODE_FILL;
	}
}


u32 _GetColorByte( f32 fUnit ) {
	return fmath_FloatToU32( FMATH_MAX( 0.0f, FMATH_MIN( 1.0f, fUnit ) ) * 255.0f );
}

// These shapes have no normals. Direct3D takes 0, and with that, the reflection is the way from the camera to
// the vertex.
CFVec2 _GetST( const FDrawVtx_t &Vtx, const CFMtx43A &ModelToView ) {
	CFVec3A From;
	f32 fMove = 1.0f;
	if( _State.nCoords == Coords_e::ST ) {
		// Direct3D adds the third row of the matrix to these, and not the position.
		From.Set( Vtx.ST.x, Vtx.ST.y, 1.0f );
		fMove = 0.0f;
	} else if( _State.nCoords == Coords_e::CAMSPACE_NORMAL ) {
		From.Zero();
	} else {
		From.Set( Vtx.Pos_MS );
		ModelToView.MulPoint( From );
		if( _State.nCoords == Coords_e::CAMSPACE_REFLECTION ) {
			From.Unitize();
		}
	}

	if( !_State.bCoordMtx ) {
		return CFVec2( From.x, From.y );
	}
	const CFMtx43A &Mtx = _State.CoordMtx;
	return CFVec2( From.x * Mtx.m_vX.x + From.y * Mtx.m_vY.x + From.z * Mtx.m_vZ.x + fMove * Mtx.m_vP.x,
				   From.x * Mtx.m_vX.y + From.y * Mtx.m_vY.y + From.z * Mtx.m_vZ.y + fMove * Mtx.m_vP.y );
}

FVkDrawVtx_t _Convert( const FDrawVtx_t &Vtx, const CFMtx43A &ModelToView ) {
	const CFColorRGBA &Color = Vtx.ColorRGBA;
	const CFVec2 ST = _GetST( Vtx, ModelToView );
	return { Vtx.Pos_MS.x, Vtx.Pos_MS.y, Vtx.Pos_MS.z,
			 _GetColorByte( Color.fAlpha ) << 24 | _GetColorByte( Color.fRed ) << 16 | _GetColorByte( Color.fGreen ) << 8 | _GetColorByte( Color.fBlue ),
			 ST.x, ST.y };
}


// Returns how many vertices there are now: Vulkan has no quads, so each becomes two triangles.
// paIndices can be NULL.
u32 _CopyVertices( FDrawPrimType_e nPrimType, const FDrawVtx_t *paVertices, const u16 *paIndices, u32 nCount,
				   const CFMtx43A &ModelToView, FVkFrameData_t *pData ) {
	static constexpr u32 _QUAD_CORNERS[6] = { 0, 1, 3, 1, 2, 3 };
	const auto Get = [&]( u32 i ) { return _Convert( paVertices[paIndices ? paIndices[i] : i], ModelToView ); };

	const bool bQuads = ( nPrimType == FDRAW_PRIMTYPE_QUADLIST );
	const u32 nCopies = bQuads ? nCount / 4 * 6 : nCount;
	if( !nCopies || !fvk_memory_AllocFrameData( nCopies * sizeof( FVkDrawVtx_t ), sizeof( f32 ), pData ) ) {
		return 0;
	}
	FVkDrawVtx_t *pDest = (FVkDrawVtx_t *)pData->pData;
	for( u32 i = 0; i < nCopies; ++i ) {
		pDest[i] = Get( bQuads ? i / 6 * 4 + _QUAD_CORNERS[i % 6] : i );
	}
	return nCopies;
}


// With the states as they are now
void _DrawVertices( FDrawPrimType_e nPrimType, const CFMtx43A &ModelToView, const FVkFrameData_t &Vertices, u32 nVertices ) {
	// This is the only function without a texture. The one that is set can be old then.
	Constants_t Constants = {};
	if( _State.nColorFunc != FDRAW_COLORFUNC_DECAL_AI && !ftex_vk_Get( _State.Texture, &Constants.Texture ) ) {
		FVK_NOT_DRAWN_YET();
		return;
	}

	const VkPrimitiveTopology nTopology = _GetTopology( nPrimType );
	const Blend_t Blend = _GetBlend( _State.nBlendOp );
	FVkPipelineKey_t Key = {};
	Key.nShaders = FVK_SHADERS_DRAW;
	Key.nTopology = _GetTopologyKind( nTopology );
	Key.nFill = _GetFill();
	Key.nBlendSrc = Blend.nSrc;
	Key.nBlendDst = Blend.nDst;
	Key.nColorMask = _State.nColorMask;
	Key.anVariant[0] = _State.nAlphaTest;
	Key.anVariant[1] = _State.nColorFunc;
	const VkPipeline hPipeline = fvk_pipeline_Get( Key );

	fviewport_vk_GetToPicture( ModelToView, Constants.aafToPicture );
	Constants.fDepthBias = _State.fDepthBias;
	Constants.nAlphaReference = _State.nAlphaReference;

	const VkCommandBuffer hCommands = hPipeline ? fvk_frame_BeginDrawing() : VK_NULL_HANDLE;
	if( !hCommands || !fviewport_vk_Apply( hCommands ) ) {
		return;
	}

	vkCmdBindPipeline( hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, hPipeline );
	fvk_texture_Bind( hCommands, fvk_pipeline_GetLayout() );
	vkCmdPushConstants( hCommands, fvk_pipeline_GetLayout(), _CONSTANT_STAGES, 0, sizeof( Constants ), &Constants );
	vkCmdBindVertexBuffers( hCommands, 0, 1, &Vertices.hBuffer, &Vertices.nOffset );
	vkCmdSetPrimitiveTopology( hCommands, nTopology );
	vkCmdSetCullMode( hCommands, _State.nCull );
	vkCmdSetDepthWriteEnable( hCommands, _State.bDepthWrite );
	vkCmdSetDepthCompareOp( hCommands, _State.nDepthTest );
	vkCmdSetStencilTestEnable( hCommands, _State.bStencil );
	const VkStencilOpState &Stencil = _State.Stencil;
	vkCmdSetStencilOp( hCommands, VK_STENCIL_FACE_FRONT_AND_BACK, Stencil.failOp, Stencil.passOp, Stencil.depthFailOp, Stencil.compareOp );
	vkCmdSetStencilCompareMask( hCommands, VK_STENCIL_FACE_FRONT_AND_BACK, Stencil.compareMask );
	vkCmdSetStencilWriteMask( hCommands, VK_STENCIL_FACE_FRONT_AND_BACK, Stencil.writeMask );
	vkCmdSetStencilReference( hCommands, VK_STENCIL_FACE_FRONT_AND_BACK, Stencil.reference );
	vkCmdDraw( hCommands, nVertices, 1, 0, 0 );
}

void _Draw( FDrawPrimType_e nPrimType, const FDrawVtx_t *paVertices, const u16 *paIndices, u32 nCount ) {
	CFMtx43A ModelToView;
	fxfm_vk_GetModelToView( &ModelToView );
	FVkFrameData_t Vertices;
	const u32 nVertices = _CopyVertices( nPrimType, paVertices, paIndices, nCount, ModelToView, &Vertices );
	if( nVertices ) {
		_DrawVertices( nPrimType, ModelToView, Vertices, nVertices );
	}
}

}	// namespace


// Everything: Vulkan leaves none of these to the graphics card.
void fdraw_vk_WindowCreated( void ) {
	FDraw_nCapColorFunc = ( 1 << FDRAW_COLORFUNC_COUNT ) - 1;
	FDraw_nCapAlphaTest = ( 1 << FDRAW_ALPHATEST_COUNT ) - 1;
	FDraw_nCapBlendOp = ( 1 << FDRAW_BLENDOP_COUNT ) - 1;
	FDraw_nCapDepthTest = ( 1 << FDRAW_DEPTHTEST_COUNT ) - 1;
	FDraw_nDepthBitDepth = FVid_Mode.nDepthBits;
	FDraw_nStencilBitDepth = FVid_Mode.nStencilBits;
	FDraw_nStencilBitMask = ( 1 << FDraw_nStencilBitDepth ) - 1;
	FDraw_bCanDisableDepthWrites = TRUE;
	FDraw_nMaxDepthBiasValue = _MAX_BIAS_LEVEL;
}


// Fdraw.cpp sets every state after this.
void frenderback_Draw_Open( void ) {
	_State = {};
}

void frenderback_Draw_Close( void ) {
}


void frenderback_Draw_SetCullDir( FDrawCullDir_e nCullDir ) {
	switch( nCullDir ) {
	case FDRAW_CULLDIR_CW:	_State.nCull = VK_CULL_MODE_FRONT_BIT; break;		// See fvk_pipeline.cpp: clockwise is the front
	case FDRAW_CULLDIR_CCW:	_State.nCull = VK_CULL_MODE_BACK_BIT; break;
	default:				_State.nCull = VK_CULL_MODE_NONE; break;
	}
}

// This was for speed, for shapes that are known to be inside the picture.
void frenderback_Draw_EnableClipping( BOOL bEnable ) {
}

void frenderback_Draw_SetTexture( CFTexInst *pTexInst ) {
	_State.Texture = *pTexInst;
	_State.nCoords = _nNextCoords;
}

void frenderback_Draw_SetTexCoordXfmMode( FDrawTexCoordXfmMode_e nMode ) {
	_State.bCoordMtx = nMode != FDRAW_TEXCOORDXFMMODE_NONE;
	switch( nMode ) {
	case FDRAW_TEXCOORDXFMMODE_CAMSPACE_NORMAL:		_nNextCoords = Coords_e::CAMSPACE_NORMAL; break;
	case FDRAW_TEXCOORDXFMMODE_CAMSPACE_POS:		_nNextCoords = Coords_e::CAMSPACE_POS; break;
	case FDRAW_TEXCOORDXFMMODE_CAMSPACE_REFLECTION:	_nNextCoords = Coords_e::CAMSPACE_REFLECTION; break;
	default:										_nNextCoords = Coords_e::ST; break;
	}
}


void frenderback_Draw_SetTexCoordXfmMtx( const CFMtx43A *pMtx ) {
	if( pMtx ) {
		_State.CoordMtx = *pMtx;
	} else {
		_State.CoordMtx.Identity();
	}
}


void frenderback_Draw_Color_SetFunc( FDrawColorFunc_e nFunc ) {
	_State.nColorFunc = nFunc;
}

void frenderback_Draw_Color_SetMask( BOOL bMaskOffRed, BOOL bMaskOffGreen, BOOL bMaskOffBlue ) {
	_State.nColorMask = _ALL_COLORS;
	if( bMaskOffRed ) {
		_State.nColorMask &= ~VK_COLOR_COMPONENT_R_BIT;
	}
	if( bMaskOffGreen ) {
		_State.nColorMask &= ~VK_COLOR_COMPONENT_G_BIT;
	}
	if( bMaskOffBlue ) {
		_State.nColorMask &= ~VK_COLOR_COMPONENT_B_BIT;
	}
}

// For pictures with fewer than 8 bits for each colour. Ours always has 8.
void frenderback_Draw_Color_EnableDither( BOOL bEnable ) {
}

void frenderback_Draw_Alpha_SetTest( FDrawAlphaTest_e nTest, f32 fReference ) {
	_State.nAlphaTest = nTest;
	_State.nAlphaReference = (u32)( fReference * 255.0f );
}

void frenderback_Draw_Alpha_SetBlendOp( FDrawBlendOp_e nBlendOp ) {
	_State.nBlendOp = nBlendOp;
}


void frenderback_Draw_Depth_EnableWriting( BOOL bEnable ) {
	_State.bDepthWrite = bEnable != FALSE;
}

void frenderback_Draw_Depth_SetTest( FDrawDepthTest_e nTest ) {
	_State.nDepthTest = _GetCompare( nTest );
}

void frenderback_Draw_Depth_SetBiasLevel( u32 nLevel ) {
	_State.fDepthBias = (f32)nLevel * _DEPTH_PER_BIAS_LEVEL;
}

void frenderback_Draw_Stencil_SetMode( FDrawStencilTest_e nTest, u32 nReference, u32 nTestMask, u32 nWriteMask,
									   FDrawStencilOp_e nStencilFailOp, FDrawStencilOp_e nDepthFailOp, FDrawStencilOp_e nDepthPassOp ) {
	_State.bStencil = nTest != FDRAW_STENCILTEST_ALWAYS || nDepthFailOp != FDRAW_STENCILOP_KEEP || nDepthPassOp != FDRAW_STENCILOP_KEEP;
	_State.Stencil.failOp = _GetStencilOp( nStencilFailOp );
	_State.Stencil.passOp = _GetStencilOp( nDepthPassOp );
	_State.Stencil.depthFailOp = _GetStencilOp( nDepthFailOp );
	_State.Stencil.compareOp = _GetCompare( nTest );
	_State.Stencil.compareMask = nTestMask;
	_State.Stencil.writeMask = nWriteMask;
	_State.Stencil.reference = nReference;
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
	_Draw( nPrimType, paVertices, nullptr, nVtxCount );
}

void fdraw_IndexedPrimList( FDrawPrimType_e nPrimType, const FDrawVtx_t *paVertices, const u16 *paIndices, u32 nIndexCount ) {
	_Draw( nPrimType, paVertices, paIndices, nIndexCount );
}


// Lines are always one pixel wide on PC.
void fdraw_SetLineWidth( f32 fWidth ) {
}


// What ftext.cpp and the renderer share, without a header
extern FText_FTextPrintfLetter_t *FText_paoPrintfLetters;
extern void ftext_CalculateLetterCoordinates( FText_FTextPrintfLetter_t *pLetter, f32 *pfUpperLeftX, f32 *pfUpperRightX,
											  f32 *pfLowerLeftX, f32 *pfLowerRightX, f32 *pfUpperY, f32 *pfLowerY );
extern void ftext_DrawTexturePageCharacters( FDataFntFile_Font_t *pFont, u32 nTexturePageIdx );

// All letters of this frame that are on one texture of a font. ftext.cpp has set the other states.
void ftext_DrawTexturePageCharacters( FDataFntFile_Font_t *pFont, u32 nTexturePageIdx ) {
	constexpr u32 _VERTICES_PER_LETTER = 6;
	constexpr f32 _Z = 1.0f;
	const u32 nLetters = pFont->pauTextLengthPerTexturePages[nTexturePageIdx];
	FVkFrameData_t Vertices;
	if( !nLetters || !fvk_memory_AllocFrameData( nLetters * _VERTICES_PER_LETTER * sizeof( FVkDrawVtx_t ), sizeof( f32 ), &Vertices ) ) {
		return;
	}

	FVkDrawVtx_t *pDest = (FVkDrawVtx_t *)Vertices.pData;
	u32 nFound = 0;
	for( u32 i = 0; i < Fang_ConfigDefs.nText_MaxCharsPerFrame && nFound < nLetters; ++i ) {
		FText_FTextPrintfLetter_t &Letter = FText_paoPrintfLetters[i];
		if( Letter.hFont != pFont->oHandle || pFont->paoFntLetters[Letter.uFntLetterIdx].uTexurePage != nTexturePageIdx ) {
			continue;
		}

		const FDataFntFile_Letter_t &Shape = pFont->paoFntLetters[Letter.uFntLetterIdx];
		const u32 nColor = (u32)Letter.oColor.nAlpha << 24 | (u32)Letter.oColor.nRed << 16 | (u32)Letter.oColor.nGreen << 8 | Letter.oColor.nBlue;
		f32 fUpperLeftX, fUpperRightX, fLowerLeftX, fLowerRightX, fUpperY, fLowerY;
		ftext_CalculateLetterCoordinates( &Letter, &fUpperLeftX, &fUpperRightX, &fLowerLeftX, &fLowerRightX, &fUpperY, &fLowerY );
		const FVkDrawVtx_t UpperLeft = { fUpperLeftX, fUpperY, _Z, nColor, Shape.fUVUpperLeftX, Shape.fUVUpperLeftY };
		const FVkDrawVtx_t UpperRight = { fUpperRightX, fUpperY, _Z, nColor, Shape.fUVLowerRightX, Shape.fUVUpperLeftY };
		const FVkDrawVtx_t LowerLeft = { fLowerLeftX, fLowerY, _Z, nColor, Shape.fUVUpperLeftX, Shape.fUVLowerRightY };
		const FVkDrawVtx_t LowerRight = { fLowerRightX, fLowerY, _Z, nColor, Shape.fUVLowerRightX, Shape.fUVLowerRightY };
		*pDest++ = UpperLeft;
		*pDest++ = UpperRight;
		*pDest++ = LowerLeft;
		*pDest++ = UpperRight;
		*pDest++ = LowerLeft;
		*pDest++ = LowerRight;
		++nFound;
	}
	if( !nFound ) {
		return;
	}

	fdraw_SetTexture( &pFont->paoTexInsts[nTexturePageIdx] );
	CFMtx43A ModelToView;
	fxfm_vk_GetModelToView( &ModelToView );
	_DrawVertices( FDRAW_PRIMTYPE_TRILIST, ModelToView, Vertices, nFound * _VERTICES_PER_LETTER );
}
