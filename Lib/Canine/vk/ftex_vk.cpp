//////////////////////////////////////////////////////////////////////////////////////
// ftex_vk.cpp - Canine's textures (ftex.h), for the Vulkan renderer.
//
// A texture never changes on the graphics card. One that the game writes to gets a new image each time.
//
// TODO: Render targets (step 5j in docs/PORT_PLAN.md), and the bump maps of liquids (5n).
//////////////////////////////////////////////////////////////////////////////////////

#include "ftex.h"

#include <bit>
#include <cstddef>
#include <cstring>
#include <vector>

#include "fclib.h"
#include "fdisc_tex.h"
#include "fres.h"
#include "fresload.h"
#include "fvk.h"
#include "fvk_draw.h"
#include "fvk_memory.h"
#include "fvk_texture.h"
#include "fvk_upload.h"
#include "fworld.h"


// What ftex.h leaves to the renderer
struct _FTexData_s {
	FTexDef_t TexDef;
	FVkImage_t Image;			// Empty for the kinds that this renderer doesn't have yet
	u32 nTexture;				// See fvk_texture.h
};

CFTexInst CFTexInst::NullTexInst;
char FTex_szNewReflectMap[16];
char FTex_szOldReflectMap[16];


// The engine has the same numbers for the formats as the files.
static_assert( (int)FTEX_FMT_A8R8G8B8 == FDISC_TEX_ARGB_8888 && (int)FTEX_FMT_X8R8G8B8 == FDISC_TEX_XRGB_8888 &&
			   (int)FTEX_FMT_A4R4G4B4 == FDISC_TEX_ARGB_4444 && (int)FTEX_FMT_A1R5G5B5 == FDISC_TEX_ARGB_1555 &&
			   (int)FTEX_FMT_X1R5G5B5 == FDISC_TEX_XRGB_1555 && (int)FTEX_FMT_R5G6B5 == FDISC_TEX_RGB_565 &&
			   (int)FTEX_FMT_DXT1 == FDISC_TEX_DXT1 && (int)FTEX_FMT_DXT3 == FDISC_TEX_DXT3 &&
			   (int)FTEX_FMT_DXT5 == FDISC_TEX_DXT5 && (int)FTEX_FMT_X8L8V8U8 == FDISC_TEX_XLVU_8888 &&
			   (int)FTEX_FMT_COUNT == FDISC_TEX_FORMAT_COUNT, "ftex.h and fdisc_tex.h don't match" );


namespace {

FResLoadReg_t _Loader;


struct Format_t {
	VkFormat nFormat;
	VkComponentMapping Swizzle;
	u32 nBlockSide;				// 4 if the image is compressed in blocks of 4x4 texels, and otherwise 1
	u32 nBlockBytes;
};

// The formats without alpha are as opaque as in Direct3D. Returns no format for the ones that aren't here yet.
Format_t _GetFormat( u32 nTexFmt ) {
	constexpr VkComponentMapping _SAME = {};
	constexpr VkComponentMapping _OPAQUE = { VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_G, VK_COMPONENT_SWIZZLE_B, VK_COMPONENT_SWIZZLE_ONE };

	// Vulkan only promises 4 bits per channel in the order blue, green, red and alpha, from the highest bits
	// down. Ours is alpha, red, green and blue.
	constexpr VkComponentMapping _FROM_BGRA = { VK_COMPONENT_SWIZZLE_G, VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_A, VK_COMPONENT_SWIZZLE_B };

	switch( nTexFmt ) {
	case FTEX_FMT_A8R8G8B8:	return { VK_FORMAT_B8G8R8A8_UNORM, _SAME, 1, 4 };
	case FTEX_FMT_X8R8G8B8:	return { VK_FORMAT_B8G8R8A8_UNORM, _OPAQUE, 1, 4 };
	case FTEX_FMT_A4R4G4B4:	return { VK_FORMAT_B4G4R4A4_UNORM_PACK16, _FROM_BGRA, 1, 2 };
	case FTEX_FMT_A1R5G5B5:	return { VK_FORMAT_A1R5G5B5_UNORM_PACK16, _SAME, 1, 2 };
	case FTEX_FMT_X1R5G5B5:	return { VK_FORMAT_A1R5G5B5_UNORM_PACK16, _OPAQUE, 1, 2 };
	case FTEX_FMT_R5G6B5:	return { VK_FORMAT_R5G6B5_UNORM_PACK16, _SAME, 1, 2 };
	case FTEX_FMT_DXT1:		return { VK_FORMAT_BC1_RGBA_UNORM_BLOCK, _SAME, 4, 8 };
	case FTEX_FMT_DXT3:		return { VK_FORMAT_BC2_UNORM_BLOCK, _SAME, 4, 16 };
	case FTEX_FMT_DXT5:		return { VK_FORMAT_BC3_UNORM_BLOCK, _SAME, 4, 16 };
	default:				return {};
	}
}

// Down to one texel, or one block.
u32 _GetMaxLevels( const FTexInfo_t &Info, const Format_t &Format ) {
	return std::bit_width( FMATH_MAX( (u32)Info.nTexelsAcross, (u32)Info.nTexelsDown ) / Format.nBlockSide );
}


// The Xbox keeps texels that are near each other close together in memory too: the bits of a texel's place are
// those of x and y by turns, x first, for as long as both have any. This puts them in rows.
template<class Texel_t> void _Unswizzle( const void *pSource, u32 nWidth, u32 nHeight, void *pDest ) {
	u32 nMaskX = 0, nMaskY = 0;
	for( u32 nSide = 1, nBit = 1; nSide < nWidth || nSide < nHeight; nSide <<= 1 ) {
		if( nSide < nWidth ) {
			nMaskX |= nBit;
			nBit <<= 1;
		}
		if( nSide < nHeight ) {
			nMaskY |= nBit;
			nBit <<= 1;
		}
	}

	// Subtracting the mask adds 1 to the number whose bits are at the places of the mask.
	const Texel_t *pFrom = (const Texel_t *)pSource;
	Texel_t *pTo = (Texel_t *)pDest;
	for( u32 i = 0, nY = 0; i < nHeight; ++i, nY = ( nY - nMaskY ) & nMaskY ) {
		for( u32 k = 0, nX = 0; k < nWidth; ++k, nX = ( nX - nMaskX ) & nMaskX ) {
			*pTo++ = pFrom[nX | nY];
		}
	}
}


void _ReleaseImage( FTexData_t *pTexture ) {
	fvk_texture_Remove( pTexture->nTexture );
	pTexture->nTexture = 0;
	fvk_memory_DestroyImage( &pTexture->Image );
}

void _DestroyTexture( void *pTexture ) {
	_ReleaseImage( (FTexData_t *)pTexture );
}


// Gives the texture a new image with these pixels: every level, largest first. What was drawn before with the
// old one stays as it is.
bool _SetPixels( FTexData_t *pTexture, const void *pPixels ) {
	const FTexInfo_t &Info = pTexture->TexDef.TexInfo;
	const Format_t Format = _GetFormat( Info.nTexFmt );
	if( Format.nFormat == VK_FORMAT_UNDEFINED ) {
		FVK_NOT_DRAWN_YET();
		return true;
	}

	// Compressed textures are never swizzled.
	const bool bSwizzled = ( Info.nFlags & FTEX_FLAG_LOAD_IN_PLACE ) && Format.nBlockSide == 1;
	std::vector<FVkLevel_t> Levels( Info.nLodCount );
	u32 nBytes = 0;
	for( u32 i = 0; i < Info.nLodCount; ++i ) {
		const u32 nAcross = FMATH_MAX( 1u, ( (u32)Info.nTexelsAcross >> i ) / Format.nBlockSide );
		const u32 nDown = FMATH_MAX( 1u, ( (u32)Info.nTexelsDown >> i ) / Format.nBlockSide );
		Levels[i] = { (const u8 *)pPixels + nBytes, nAcross * nDown * Format.nBlockBytes };
		nBytes += Levels[i].nBytes;
	}

	std::vector<u8> Rows( bSwizzled ? nBytes : 0 );
	for( u32 i = 0, nAt = 0; bSwizzled && i < Info.nLodCount; ++i ) {
		const u32 nAcross = FMATH_MAX( 1u, (u32)Info.nTexelsAcross >> i );
		const u32 nDown = FMATH_MAX( 1u, (u32)Info.nTexelsDown >> i );
		if( Format.nBlockBytes == 4 ) {
			_Unswizzle<u32>( Levels[i].pPixels, nAcross, nDown, &Rows[nAt] );
		} else {
			_Unswizzle<u16>( Levels[i].pPixels, nAcross, nDown, &Rows[nAt] );
		}
		Levels[i].pPixels = &Rows[nAt];
		nAt += Levels[i].nBytes;
	}

	const FVkImageDesc_t Desc = { Format.nFormat, { Info.nTexelsAcross, Info.nTexelsDown }, Info.nLodCount,
								  VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, Format.Swizzle };
	FVkImage_t Image;
	if( !fvk_memory_CreateImage( Desc, &Image ) ) {
		return false;
	}
	const u32 nTexture = fvk_upload_Image( Image, Levels.data() ) ? fvk_texture_Add( Image ) : 0;
	if( !nTexture ) {
		fvk_memory_DestroyImage( &Image );
		return false;
	}
	_ReleaseImage( pTexture );
	pTexture->Image = Image;
	pTexture->nTexture = nTexture;
	return true;
}



// Belongs to the resource hRes, or to a new one with the name of the texture if there is none.
FTexData_t *_MakeTexture( const FTexInfo_t &Info, FResHandle_t hRes, FResHandle_t *phRes ) {
	FTexData_t *pTexture;
	if( hRes == FRES_NULLHANDLE ) {
		pTexture = (FTexData_t *)fres_CreateAndAllocAndZero( FTEX_RESNAME, Info.szName, _DestroyTexture, sizeof( FTexData_t ), &hRes );
	} else {
		pTexture = (FTexData_t *)fres_AllocAndZero( sizeof( FTexData_t ) );
	}
	if( phRes ) {
		*phRes = pTexture ? hRes : FRES_NULLHANDLE;
	}
	if( !pTexture ) {
		return nullptr;
	}
	pTexture->TexDef.TexInfo = Info;
	pTexture->TexDef.pTexData = pTexture;
	return pTexture;
}


// A texture that the game draws into or fills by itself, with what it needs to use it.
CFTexInst *_MakeDynamicTexture( u32 nWidth, u32 nHeight, FTexFmt_e nFormat, u8 nFlags, cchar *pszName, FResHandle_t hRes, FResHandle_t *phRes ) {
	FTexInfo_t Info = {};
	fclib_strncpy( Info.szName, pszName ? pszName : FTEX_DEFAULT_RENDER_TARGET_NAME, FDATA_TEXNAME_LEN );
	Info.nTexFmt = (u8)nFormat;
	Info.nFlags = nFlags;
	Info.nLodCount = 1;
	Info.nTexelsAcross = (u16)nWidth;
	Info.nTexelsDown = (u16)nHeight;

	const FResFrame_t ResFrame = fres_GetFrame();
	FTexData_t *pTexture = _MakeTexture( Info, hRes, phRes );
	CFTexInst *pTexInst = pTexture ? fnew CFTexInst : nullptr;
	if( !pTexInst ) {
		fres_ReleaseFrame( ResFrame );
		if( phRes ) {
			*phRes = FRES_NULLHANDLE;
		}
		return nullptr;
	}
	pTexInst->SetTexDef( &pTexture->TexDef );
	pTexInst->SetTexBufferData( pTexture, pTexture );
	return pTexInst;
}


BOOL _LoadTexture( FResHandle_t hRes, void *pLoadedBase, u32 nLoadedBytes, cchar *pszResName ) {
	FTexInfo_t Info;
	const void *pImage = ftex_ReadTexture( pLoadedBase, nLoadedBytes, FDISC_TEX_FILE_IMAGE_ALIGN, &Info );
	if( !pImage ) {
		DEVPRINTF( "ftex: texture '%s' is damaged.\n", pszResName );
		return FALSE;
	}

	// The name in the file can be another one.
	std::memset( Info.szName, 0, sizeof( Info.szName ) );
	fclib_strncpy( Info.szName, pszResName, FDATA_TEXNAME_LEN );

	const FTexDef_t *pTexDef = ftex_CreateTexture( &Info, pImage, NULL, hRes );
	if( !pTexDef ) {
		return FALSE;
	}
	fres_SetBase( hRes, pTexDef->pTexData );
	return TRUE;
}


// Each level has its own render targets.
BOOL _WorldChanged( FWorldEvent_e nEvent ) {
	if( nEvent == FWORLD_EVENT_WORLD_PRELOAD || nEvent == FWORLD_EVENT_WORLD_POSTDESTROY ) {
		ftex_ClearRenderTargets();
	}
	return TRUE;
}

}	// namespace


BOOL ftex_ModuleStartup( void ) {
	FTex_szNewReflectMap[0] = 0;
	FTex_szOldReflectMap[0] = 0;

	_Loader = {};
	fres_CopyType( _Loader.sResType, FTEX_RESNAME );
	_Loader.pszFileExtension = "tga";
	_Loader.nMemType = FRESLOAD_MEMTYPE_TEMP;
	_Loader.nAlignment = FTEX_SOURCE_IMAGE_BYTE_ALIGNMENT;
	_Loader.pFcnCreate = _LoadTexture;
	_Loader.pFcnDestroy = _DestroyTexture;
	return fresload_RegisterHandler( &_Loader );
}


void ftex_ModuleShutdown( void ) {
}


BOOL ftex_vk_WindowCreated( void ) {
	fworld_RegisterWorldCallbackFunction( _WorldChanged );
	return TRUE;
}


void ftex_vk_WindowDestroyed( void ) {
	fworld_UnregisterWorldCallbackFunction( _WorldChanged );
}


const void *ftex_ReadTexture( const void *pFile, u32 nFileBytes, u32 nImageAlign, FTexInfo_t *pTexInfo ) {
	FDiscTex Tex;
	if( !fdisc_ReadTex( FDiscView( pFile, nFileBytes ), nImageAlign, &Tex ) ) {
		return nullptr;
	}

	*pTexInfo = {};
	static_assert( sizeof( pTexInfo->szName ) == sizeof( Tex.pHeader->szName ) );
	std::memcpy( pTexInfo->szName, Tex.pHeader->szName, sizeof( pTexInfo->szName ) );
	pTexInfo->nTexFmt = Tex.pHeader->nFormat;
	pTexInfo->nPalFmt = Tex.pHeader->nPaletteFormat;
	pTexInfo->nFlags = Tex.pHeader->nFlags;
	pTexInfo->nLodCount = Tex.pHeader->nLevels;
	pTexInfo->nTexelsAcross = Tex.pHeader->nWidth;
	pTexInfo->nTexelsDown = Tex.pHeader->nHeight;
	return Tex.pImage;
}


FTexDef_t *ftex_CreateTexture( const FTexInfo_t *pTexInfo, const void *pSrcImage, const FTexPalette_t *pPalette, FResHandle_t hRes, FResHandle_t *phRes ) {
	FASSERT( pTexInfo->nTexFmt < FTEX_FMT_COUNT );
	FASSERT( !pPalette );

	// The file can have more levels than make sense.
	FTexInfo_t Info = *pTexInfo;
	const Format_t Format = _GetFormat( Info.nTexFmt );
	if( Format.nFormat != VK_FORMAT_UNDEFINED ) {
		Info.nLodCount = (u8)FMATH_MAX( 1u, FMATH_MIN( (u32)Info.nLodCount, _GetMaxLevels( Info, Format ) ) );
	}

	const FResFrame_t ResFrame = fres_GetFrame();
	FTexData_t *pTexture = _MakeTexture( Info, hRes, phRes );
	if( !pTexture || ( pSrcImage && !_SetPixels( pTexture, pSrcImage ) ) ) {
		DEVPRINTF( "ftex: texture '%s' can't be made.\n", Info.szName );
		fres_ReleaseFrame( ResFrame );
		if( phRes ) {
			*phRes = FRES_NULLHANDLE;
		}
		return nullptr;
	}
	return &pTexture->TexDef;
}


BOOL ftex_ModifyTexture( FTexDef_t *pTexDef, const void *pSrcImage, const FTexPalette_t *pPalette ) {
	FASSERT( !pPalette );
	if( !pTexDef || !pSrcImage || !( pTexDef->TexInfo.nFlags & FTEX_FLAG_DYNAMIC ) ) {
		return TRUE;
	}
	return _SetPixels( pTexDef->pTexData, pSrcImage );
}


bool ftex_vk_Get( const CFTexInst &TexInst, FVkTexture_t *pTexture ) {
	const u32 nFlags = TexInst.GetFlags();
	pTexture->nTexture = 0;
	pTexture->nSampler = ( ( nFlags & CFTexInst::FLAG_WRAP_S ) ? FVK_SAMPLER_WRAP_S : 0 ) |
						 ( ( nFlags & CFTexInst::FLAG_WRAP_T ) ? FVK_SAMPLER_WRAP_T : 0 ) |
						 ( ( nFlags & CFTexInst::FLAG_MAGFILTER_NO_BILINEAR ) ? 0 : FVK_SAMPLER_MAG_LINEAR ) |
						 ( ( nFlags & CFTexInst::FLAG_MINFILTER_NO_BILINEAR ) ? 0 : FVK_SAMPLER_MIN_LINEAR ) |
						 ( ( nFlags & CFTexInst::FLAG_MINFILTER_NO_TRILINEAR ) ? 0 : FVK_SAMPLER_MIP_LINEAR );
	pTexture->fMipBias = TexInst.GetMipmapBias();
	if( !TexInst.GetTexDef() ) {
		return true;
	}
	pTexture->nTexture = TexInst.GetTexDef()->pTexData->nTexture;
	return pTexture->nTexture != 0;
}


CFTexInst *ftex_CreateRenderTarget( u32 nTexelsAcross, u32 nTexelsDown, FTexRenderTargetFmt_e nFormat, cchar *pszName, BOOL bPow2,
									FResHandle_t hRes, FResHandle_t *phRes, FTextureType_e nType, BOOL bDoubleBuffer ) {
	CFTexInst *pTexInst = _MakeDynamicTexture( nTexelsAcross, nTexelsDown, FTEX_FMT_A8R8G8B8, FTEX_FLAG_RENDERTARGET, pszName, hRes, phRes );
	if( pTexInst ) {
		pTexInst->SetFlag( CFTexInst::FLAG_RENDERTARGET );
		if( bPow2 ) {
			pTexInst->SetFlag( CFTexInst::FLAG_POW2 );
		}
		if( nType == FTEX_CUBE ) {
			pTexInst->SetFlag( CFTexInst::FLAG_CUBEMAP );
		}
	}
	return pTexInst;
}


// Without a size, this is 640x480, or 512x512 if it has to be powers of 2.
CFTexInst *ftex_CreateRenderTarget_FullScreen( FTexRenderTargetFmt_e nFormat, cchar *pszName, BOOL bPow2, FResHandle_t hRes, FResHandle_t *phRes,
											   u32 nTexelsAcross, u32 nTexelsDown, FTextureType_e nType, BOOL bDoubleBuffer ) {
	if( !nTexelsAcross || !nTexelsDown ) {
		nTexelsAcross = bPow2 ? 512 : 640;
		nTexelsDown = bPow2 ? 512 : 480;
	}
	CFTexInst *pTexInst = ftex_CreateRenderTarget( nTexelsAcross, nTexelsDown, nFormat, pszName, bPow2, hRes, phRes, nType, bDoubleBuffer );
	if( pTexInst ) {
		pTexInst->SetFlag( CFTexInst::FLAG_FULLSCREEN );
	}
	return pTexInst;
}


CFTexInst *ftex_CreateDynamicEMBM( u32 nTexelsAcross, u32 nTexelsDown, cchar *pszName, FResHandle_t hRes, FResHandle_t *phRes ) {
	return _MakeDynamicTexture( nTexelsAcross, nTexelsDown, FTEX_FMT_X8L8V8U8, FTEX_FLAG_DYNAMIC, pszName, hRes, phRes );
}


void ftex_HeightMapToEMBM( CFTexInst *pTex, f32 *pfData, BOOL bVec3 ) {
	FVK_NOT_DRAWN_YET();
}


void ftex_ReleaseTex( CFTexInst *pTex ) {
	// There is nothing to release yet besides the resource.
}


BOOL ftex_AddRenderTarget( CFTexInst *pTexInst, ftex_RenderTarget_Callback pCallback, BOOL bRenderWorld, u32 nMaxRenderFreq,
						   BOOL bAutoClearColor, BOOL bAutoClearDepth, void *pUserData, BOOL bAllowLiquid, BOOL bForceNoLag ) {
	FVK_NOT_DRAWN_YET();
	return TRUE;
}


void ftex_ActivateRenderTarget( CFTexInst *pTexInst, BOOL bActive ) {
}


void ftex_FlushRenderTarget( CFTexInst *pTexInst ) {
	pTexInst->SetFlag( CFTexInst::FLAG_FLUSH_RENDERTARGET );
}


void ftex_StaggerRenderTarget( u8 nStaggerID ) {
}


void ftex_RenderTarget_SetAlphaTex( CFTexInst *pTexInst, CFTexInst *pAlphaTex ) {
}


// Returns whether the level itself should be drawn too.
BOOL ftex_HandleRenderTargets( void ) {
	return TRUE;
}


void ftex_ClearRenderTargets( void ) {
}
