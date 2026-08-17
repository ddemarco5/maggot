//////////////////////////////////////////////////////////////////////////////////////
// d3dx8tex.h (dx9shim) - Minimal D3DX texture helpers used by Fang2.
//
//   D3DXLoadSurfaceFromMemory - implemented for same-format copies plus the
//                               format conversions Fang2 actually requests.
//   D3DXCreateCubeTexture     - thin wrapper over CreateCubeTexture.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _DX9SHIM_D3DX8TEX_H_
#define _DX9SHIM_D3DX8TEX_H_ 1

#include <d3d9.h>

#define D3DX_DEFAULT      ((UINT)-1)
#define D3DX_FILTER_NONE  (1 << 0)
#define D3DX_FILTER_POINT (2 << 0)
#define D3DX_FILTER_LINEAR (3 << 0)

typedef struct _D3DXIMAGE_INFO {
    UINT      Width;
    UINT      Height;
    UINT      Depth;
    UINT      MipLevels;
    D3DFORMAT Format;
} D3DXIMAGE_INFO;

extern HRESULT D3DXLoadSurfaceFromMemory(
    IDirect3DSurface9 *pDestSurface,
    const PALETTEENTRY *pDestPalette,
    const RECT        *pDestRect,
    const void        *pSrcMemory,
    D3DFORMAT          SrcFormat,
    UINT               SrcPitch,
    const PALETTEENTRY *pSrcPalette,
    const RECT        *pSrcRect,
    DWORD              Filter,
    D3DCOLOR           ColorKey );

extern HRESULT D3DXCreateCubeTexture(
    IDirect3DDevice9  *pDevice,
    UINT               Size,
    UINT               MipLevels,
    DWORD              Usage,
    D3DFORMAT          Format,
    D3DPOOL            Pool,
    IDirect3DCubeTexture9 **ppCubeTexture );

#endif // _DX9SHIM_D3DX8TEX_H_
