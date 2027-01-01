//////////////////////////////////////////////////////////////////////////////////////
// ftex_vk.cpp - Canine's textures (ftex.h), for the Vulkan renderer.
//
// The game can load textures, make them and ask for their size. Their pixels aren't kept yet.
//
// TODO: Images in Vulkan (step 5e in docs/PORT_PLAN.md), render targets (5j), and the bump maps
// of liquids (5n).
//////////////////////////////////////////////////////////////////////////////////////

#include "ftex.h"

#include <cstddef>
#include <cstring>

#include "fclib.h"
#include "fdisc_tex.h"
#include "fres.h"
#include "fresload.h"
#include "fvk.h"
#include "fworld.h"


// What ftex.h leaves to the renderer
struct _FTexData_s {
	FTexDef_t TexDef;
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


// Belongs to the resource hRes, or to a new one with the name of the texture if there is none.
FTexData_t *_MakeTexture( const FTexInfo_t &Info, FResHandle_t hRes, FResHandle_t *phRes ) {
	FTexData_t *pTexture;
	if( hRes == FRES_NULLHANDLE ) {
		pTexture = (FTexData_t *)fres_CreateAndAllocAndZero( FTEX_RESNAME, Info.szName, NULL, sizeof( FTexData_t ), &hRes );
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

	FTexData_t *pTexture = _MakeTexture( *pTexInfo, hRes, phRes );
	return pTexture ? &pTexture->TexDef : nullptr;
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
