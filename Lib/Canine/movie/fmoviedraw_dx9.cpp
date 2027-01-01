//////////////////////////////////////////////////////////////////////////////////////
// fmoviedraw_dx9.cpp - Canine movie drawing, on Direct3D 9.
//
// TODO: Goes with the rest of Direct3D when Canine has its Vulkan renderer.
//////////////////////////////////////////////////////////////////////////////////////

#include "fmoviedraw.h"

#include <algorithm>
#include <cstring>

#include "dx/fdx8.h"


namespace {

struct Vertex_t {
	float x, y, z, rhw;
	float u, v;
};
constexpr DWORD _VERTEX_FORMAT = D3DFVF_XYZRHW | D3DFVF_TEX1;

struct State_t {
	u32 nState;
	DWORD nValue;
};

// No depth, no blending, no lighting: just the texture.
constexpr State_t _RENDER_STATES[] = {
	{ D3DRS_ZENABLE, D3DZB_FALSE },
	{ D3DRS_ZWRITEENABLE, FALSE },
	{ D3DRS_STENCILENABLE, FALSE },
	{ D3DRS_ALPHATESTENABLE, FALSE },
	{ D3DRS_ALPHABLENDENABLE, FALSE },
	{ D3DRS_CULLMODE, D3DCULL_NONE },
	{ D3DRS_FILLMODE, D3DFILL_SOLID },
	{ D3DRS_LIGHTING, FALSE },
	{ D3DRS_FOGENABLE, FALSE },
	{ D3DRS_CLIPPLANEENABLE, 0 },
	{ D3DRS_SCISSORTESTENABLE, FALSE },
	{ D3DRS_COLORWRITEENABLE, 0xf },
};
constexpr State_t _TEXTURE_STATES[] = {
	{ D3DTSS_COLOROP, D3DTOP_SELECTARG1 },
	{ D3DTSS_COLORARG1, D3DTA_TEXTURE },
	{ D3DTSS_ALPHAOP, D3DTOP_DISABLE },
	{ D3DTSS_TEXCOORDINDEX, 0 },
	{ D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE },
};
constexpr State_t _SAMPLER_STATES[] = {
	{ D3DSAMP_MINFILTER, D3DTEXF_LINEAR },
	{ D3DSAMP_MAGFILTER, D3DTEXF_LINEAR },
	{ D3DSAMP_MIPFILTER, D3DTEXF_NONE },
	{ D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP },
	{ D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP },
	{ D3DSAMP_SRGBTEXTURE, FALSE },
};

IDirect3DTexture9 *_pTexture;
u32 _nTextureWidth, _nTextureHeight;


bool _FillTexture( const u32 *pPixels, u32 nWidth, u32 nHeight ) {
	if( !_pTexture || _nTextureWidth != nWidth || _nTextureHeight != nHeight ) {
		fmoviedraw_Release();
		if( FAILED( FDX8_pDev->CreateTexture( nWidth, nHeight, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &_pTexture ) ) ) {
			DEVPRINTF( "[ FMOVIE2 ] Error: Could not make a texture of %ux%u.\n", nWidth, nHeight );
			_pTexture = nullptr;
			return false;
		}
		_nTextureWidth = nWidth;
		_nTextureHeight = nHeight;
	}

	D3DLOCKED_RECT Locked;
	if( FAILED( _pTexture->LockRect( 0, &Locked, nullptr, 0 ) ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error: Could not write to the movie's texture.\n" );
		return false;
	}
	for( u32 y = 0; y < nHeight; ++y ) {
		std::memcpy( (u8 *)Locked.pBits + (ptrdiff_t)y * Locked.Pitch, pPixels + (size_t)y * nWidth, (size_t)nWidth * sizeof( u32 ) );
	}
	_pTexture->UnlockRect( 0 );
	return true;
}

}	// namespace


BOOL fmoviedraw_Draw( const u32 *pPixels, u32 nWidth, u32 nHeight ) {
	if( pPixels ? !_FillTexture( pPixels, nWidth, nHeight ) : !_pTexture ) {
		return FALSE;
	}

	// The picture goes where the engine is drawing, which isn't always the back buffer.
	D3DSURFACE_DESC Target;
	if( FAILED( FDX8_pSurfBack->GetDesc( &Target ) ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error: Could not get the size of the screen.\n" );
		return FALSE;
	}

	const float fTargetWidth = (float)Target.Width, fTargetHeight = (float)Target.Height;
	const float fScale = (std::min)( fTargetWidth / (float)nWidth, fTargetHeight / (float)nHeight );
	const float fWidth = (float)nWidth * fScale, fHeight = (float)nHeight * fScale;
	// In Direct3D 9, whole numbers are the middle of a pixel, not its corner.
	const float fLeft = (fTargetWidth - fWidth) / 2.0f - 0.5f, fTop = (fTargetHeight - fHeight) / 2.0f - 0.5f;
	const Vertex_t aVertices[] = {
		{ fLeft,			fTop,			0.0f, 1.0f, 0.0f, 0.0f },
		{ fLeft + fWidth,	fTop,			0.0f, 1.0f, 1.0f, 0.0f },
		{ fLeft,			fTop + fHeight,	0.0f, 1.0f, 0.0f, 1.0f },
		{ fLeft + fWidth,	fTop + fHeight,	0.0f, 1.0f, 1.0f, 1.0f },
	};

	// The engine remembers what it has set and doesn't set it again, so everything has to be put back.
	IDirect3DStateBlock9 *pSaved = nullptr;
	if( FAILED( FDX8_pDev->CreateStateBlock( D3DSBT_ALL, &pSaved ) ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error: Could not save the state of Direct3D.\n" );
		return FALSE;
	}

	FDX8_pDev->SetVertexShader( (IDirect3DVertexShader9 *)nullptr );
	FDX8_pDev->SetPixelShader( (IDirect3DPixelShader9 *)nullptr );
	FDX8_pDev->SetFVF( _VERTEX_FORMAT );
	FDX8_pDev->SetTexture( 0, _pTexture );
	for( const State_t &State : _RENDER_STATES ) {
		FDX8_pDev->SetRenderState( (D3DRENDERSTATETYPE)State.nState, State.nValue );
	}
	for( const State_t &State : _TEXTURE_STATES ) {
		FDX8_pDev->SetTextureStageState( 0, (D3DTEXTURESTAGESTATETYPE)State.nState, State.nValue );
	}
	for( const State_t &State : _SAMPLER_STATES ) {
		FDX8_pDev->SetSamplerState( 0, (D3DSAMPLERSTATETYPE)State.nState, State.nValue );
	}
	FDX8_pDev->SetTextureStageState( 1, D3DTSS_COLOROP, D3DTOP_DISABLE );
	const D3DVIEWPORT9 Viewport = { 0, 0, Target.Width, Target.Height, 0.0f, 1.0f };
	FDX8_pDev->SetViewport( &Viewport );

	const HRESULT hResult = FDX8_pDev->DrawPrimitiveUP( D3DPT_TRIANGLESTRIP, 2, aVertices, sizeof( Vertex_t ) );

	pSaved->Apply();
	pSaved->Release();
	return SUCCEEDED( hResult );
}


void fmoviedraw_Release( void ) {
	if( _pTexture ) {
		_pTexture->Release();
		_pTexture = nullptr;
	}
	_nTextureWidth = _nTextureHeight = 0;
}
