//////////////////////////////////////////////////////////////////////////////////////
// d3d8.h (dx9shim) - Maps the DX8 API surface used by Fang2 onto Direct3D 9.
//
// This header shadows the real (unavailable) DX8 SDK header. It is picked up via
// the port\dx9shim include directory. Strategy:
//   - Interface/struct names:  typedef the *8 names to their *9 equivalents.
//   - Methods that only gained trailing/leading params in DX9: function-like
//     macros with the same name (safe: expansion is not recursive).
//   - DWORD shader handles (DX8) vs interface pointers (DX9): a small handle
//     table implemented in dx9shim.cpp; call sites are redirected to fdx9_*.
//   - DX8 D3DVSD_* vertex-shader declarations: token stream parser converts to
//     D3DVERTEXELEMENT9 at CreateVertexShader time (see dx9shim.cpp).
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _DX9SHIM_D3D8_H_
#define _DX9SHIM_D3D8_H_ 1

#define DIRECT3D_VERSION 0x0900
#include <d3d9.h>
#include <d3d9caps.h>

//////////////////////////////////////////////////////////////////////////////////////
// Interface + struct aliases
//////////////////////////////////////////////////////////////////////////////////////

typedef IDirect3D9              IDirect3D8;
typedef IDirect3DDevice9        IDirect3DDevice8;
typedef IDirect3DResource9      IDirect3DResource8;
typedef IDirect3DBaseTexture9   IDirect3DBaseTexture8;
typedef IDirect3DTexture9       IDirect3DTexture8;
typedef IDirect3DCubeTexture9   IDirect3DCubeTexture8;
typedef IDirect3DVolumeTexture9 IDirect3DVolumeTexture8;
typedef IDirect3DSurface9       IDirect3DSurface8;
typedef IDirect3DVolume9        IDirect3DVolume8;
typedef IDirect3DVertexBuffer9  IDirect3DVertexBuffer8;
typedef IDirect3DIndexBuffer9   IDirect3DIndexBuffer8;
typedef IDirect3DSwapChain9     IDirect3DSwapChain8;

typedef IDirect3D9              *LPDIRECT3D8;
typedef IDirect3DDevice9        *LPDIRECT3DDEVICE8;
typedef IDirect3DBaseTexture9   *LPDIRECT3DBASETEXTURE8;
typedef IDirect3DTexture9       *LPDIRECT3DTEXTURE8;
typedef IDirect3DCubeTexture9   *LPDIRECT3DCUBETEXTURE8;
typedef IDirect3DVolumeTexture9 *LPDIRECT3DVOLUMETEXTURE8;
typedef IDirect3DSurface9       *LPDIRECT3DSURFACE8;
typedef IDirect3DVertexBuffer9  *LPDIRECT3DVERTEXBUFFER8;
typedef IDirect3DIndexBuffer9   *LPDIRECT3DINDEXBUFFER8;

typedef D3DCAPS9                D3DCAPS8;
typedef D3DADAPTER_IDENTIFIER9  D3DADAPTER_IDENTIFIER8;
typedef D3DVIEWPORT9            D3DVIEWPORT8;
typedef D3DMATERIAL9            D3DMATERIAL8;
typedef D3DLIGHT9               D3DLIGHT8;

// DX8's D3DENUM_NO_WHQL_LEVEL has no DX9 equivalent (WHQL level is simply not
// queried unless requested); define it away.
#ifndef D3DENUM_NO_WHQL_LEVEL
#define D3DENUM_NO_WHQL_LEVEL 0
#endif

// D3DSWAPEFFECT_COPY_VSYNC was removed in DX9; COPY + presentation interval
// covers the same intent.
#define D3DSWAPEFFECT_COPY_VSYNC D3DSWAPEFFECT_COPY

// DX8 present-parameter field name.  (DX9 renamed it and it applies to
// windowed mode as well.)
#define FullScreen_PresentationInterval PresentationInterval

// DX8 D3DCAPS8 field: MaxVertexShaderConst was renamed.
#define MaxVertexShaderConst MaxVertexShaderConst30 // placeholder; see note below
#undef MaxVertexShaderConst
// NOTE: D3DCAPS9 kept the name MaxVertexShaderConst - no mapping needed.

// Direct3DCreate8 takes the DX8 SDK version constant; ignore it.
#define D3D_SDK_VERSION_DX8 220
#define Direct3DCreate8(nSDKVersion) Direct3DCreate9(D3D_SDK_VERSION)

//////////////////////////////////////////////////////////////////////////////////////
// Removed render/texture-stage state names
//////////////////////////////////////////////////////////////////////////////////////

// DX8 int zbias [0..16] became DX9 float depth bias. fdx8.h's generated
// fdx8_SetRenderState_ZBIAS passes the raw int through; fdx9_MapZBiasValue
// converts it to a float bias pattern at the SetRenderState boundary.
// (Handled in dx9shim.cpp via fdx9_SetRenderState wrapper - see below.)
#define D3DRS_ZBIAS ((D3DRENDERSTATETYPE)D3DRS_DEPTHBIAS)

// DX8 D3DRS_PATCHSEGMENTS (164) has no DX9 equivalent; keeping the raw value
// makes the SetRenderState a harmless no-op (unknown states are ignored).
#define D3DRS_PATCHSEGMENTS ((D3DRENDERSTATETYPE)164)

// DX8 texture-stage states that DX9 moved to sampler states. We give them
// unique out-of-band values; fdx9_SetTextureStageState dispatches to
// SetSamplerState for them. Values chosen to not collide with real D3DTSS_*.
#define DX9SHIM_TSS_SAMPLER_BASE 0x40000000
#define D3DTSS_ADDRESSU       ((D3DTEXTURESTAGESTATETYPE)(DX9SHIM_TSS_SAMPLER_BASE + D3DSAMP_ADDRESSU))
#define D3DTSS_ADDRESSV       ((D3DTEXTURESTAGESTATETYPE)(DX9SHIM_TSS_SAMPLER_BASE + D3DSAMP_ADDRESSV))
#define D3DTSS_ADDRESSW       ((D3DTEXTURESTAGESTATETYPE)(DX9SHIM_TSS_SAMPLER_BASE + D3DSAMP_ADDRESSW))
#define D3DTSS_BORDERCOLOR    ((D3DTEXTURESTAGESTATETYPE)(DX9SHIM_TSS_SAMPLER_BASE + D3DSAMP_BORDERCOLOR))
#define D3DTSS_MAGFILTER      ((D3DTEXTURESTAGESTATETYPE)(DX9SHIM_TSS_SAMPLER_BASE + D3DSAMP_MAGFILTER))
#define D3DTSS_MINFILTER      ((D3DTEXTURESTAGESTATETYPE)(DX9SHIM_TSS_SAMPLER_BASE + D3DSAMP_MINFILTER))
#define D3DTSS_MIPFILTER      ((D3DTEXTURESTAGESTATETYPE)(DX9SHIM_TSS_SAMPLER_BASE + D3DSAMP_MIPFILTER))
#define D3DTSS_MIPMAPLODBIAS  ((D3DTEXTURESTAGESTATETYPE)(DX9SHIM_TSS_SAMPLER_BASE + D3DSAMP_MIPMAPLODBIAS))
#define D3DTSS_MAXMIPLEVEL    ((D3DTEXTURESTAGESTATETYPE)(DX9SHIM_TSS_SAMPLER_BASE + D3DSAMP_MAXMIPLEVEL))
#define D3DTSS_MAXANISOTROPY  ((D3DTEXTURESTAGESTATETYPE)(DX9SHIM_TSS_SAMPLER_BASE + D3DSAMP_MAXANISOTROPY))

// DX8 texture filter type names removed in DX9
#define D3DTEXF_FLATCUBIC   D3DTEXF_LINEAR
#define D3DTEXF_GAUSSIANCUBIC D3DTEXF_LINEAR

// DX8 cap names that were renamed/removed in DX9
#define D3DPRASTERCAPS_ZBIAS D3DPRASTERCAPS_DEPTHBIAS

//////////////////////////////////////////////////////////////////////////////////////
// DX8 vertex shader declaration tokens (removed in DX9)
//////////////////////////////////////////////////////////////////////////////////////

#define D3DVSD_TOKEN_NOP        0
#define D3DVSD_TOKEN_STREAM     1
#define D3DVSD_TOKEN_STREAMDATA 2
#define D3DVSD_TOKEN_TESSELLATOR 3
#define D3DVSD_TOKEN_CONSTMEM   4
#define D3DVSD_TOKEN_EXT        5
#define D3DVSD_TOKEN_END        7

#define D3DVSD_TOKENTYPESHIFT   29
#define D3DVSD_TOKENTYPEMASK    (7u << D3DVSD_TOKENTYPESHIFT)
#define D3DVSD_STREAMNUMBERSHIFT 0
#define D3DVSD_STREAMNUMBERMASK (0xFu << D3DVSD_STREAMNUMBERSHIFT)
#define D3DVSD_VERTEXREGSHIFT   0
#define D3DVSD_VERTEXREGMASK    (0x1Fu << D3DVSD_VERTEXREGSHIFT)
#define D3DVSD_DATATYPESHIFT    16
#define D3DVSD_DATATYPEMASK     (0xFu << D3DVSD_DATATYPESHIFT)
#define D3DVSD_SKIPCOUNTSHIFT   16
#define D3DVSD_SKIPCOUNTMASK    (0xFu << D3DVSD_SKIPCOUNTSHIFT)
#define D3DVSD_DATALOADTYPESHIFT 28
#define D3DVSD_DATALOADTYPEMASK (0x1u << D3DVSD_DATALOADTYPESHIFT)

#define D3DVSD_STREAM( _StreamNumber ) \
    (DWORD)((D3DVSD_TOKEN_STREAM << D3DVSD_TOKENTYPESHIFT) | (_StreamNumber))
#define D3DVSD_REG( _VertexRegister, _Type ) \
    (DWORD)((D3DVSD_TOKEN_STREAMDATA << D3DVSD_TOKENTYPESHIFT) | ((_Type) << D3DVSD_DATATYPESHIFT) | (_VertexRegister))
#define D3DVSD_SKIP( _DWORDCount ) \
    (DWORD)((D3DVSD_TOKEN_STREAMDATA << D3DVSD_TOKENTYPESHIFT) | 0x10000000 | ((_DWORDCount) << D3DVSD_SKIPCOUNTSHIFT))
#define D3DVSD_NOP()  0x00000000
#define D3DVSD_END()  0xFFFFFFFF

// DX8 vertex declaration data types
#define D3DVSDT_FLOAT1   0x00
#define D3DVSDT_FLOAT2   0x01
#define D3DVSDT_FLOAT3   0x02
#define D3DVSDT_FLOAT4   0x03
#define D3DVSDT_D3DCOLOR 0x04
#define D3DVSDT_UBYTE4   0x05
#define D3DVSDT_SHORT2   0x06
#define D3DVSDT_SHORT4   0x07

// DX8 canonical vertex input register assignments
#define D3DVSDE_POSITION     0
#define D3DVSDE_BLENDWEIGHT  1
#define D3DVSDE_BLENDINDICES 2
#define D3DVSDE_NORMAL       3
#define D3DVSDE_PSIZE        4
#define D3DVSDE_DIFFUSE      5
#define D3DVSDE_SPECULAR     6
#define D3DVSDE_TEXCOORD0    7
#define D3DVSDE_TEXCOORD1    8
#define D3DVSDE_TEXCOORD2    9
#define D3DVSDE_TEXCOORD3    10
#define D3DVSDE_TEXCOORD4    11
#define D3DVSDE_TEXCOORD5    12
#define D3DVSDE_TEXCOORD6    13
#define D3DVSDE_TEXCOORD7    14
#define D3DVSDE_POSITION2    15
#define D3DVSDE_NORMAL2      16

// DX8 CreateVertexShader usage flag
#ifndef D3DUSAGE_SOFTWAREPROCESSING
#define D3DUSAGE_SOFTWAREPROCESSING 0x00000010L
#endif

//////////////////////////////////////////////////////////////////////////////////////
// Shader-handle shim (DX8 DWORD handles -> DX9 interface objects)
//////////////////////////////////////////////////////////////////////////////////////
// A DX8 vertex "shader" handle is either an FVF code (low bit clear... in
// practice: FVF codes are valid FVFs; created handles are returned by
// CreateVertexShader). We return handles with bit 31 set so the two are
// unambiguous, and dispatch in fdx9_SetVertexShader.

extern HRESULT fdx9_CreateVertexShader( IDirect3DDevice9 *pDev, const DWORD *pDeclaration, const DWORD *pFunction, DWORD *pHandle, DWORD Usage );
extern HRESULT fdx9_SetVertexShader( IDirect3DDevice9 *pDev, DWORD nHandle );
extern HRESULT fdx9_DeleteVertexShader( IDirect3DDevice9 *pDev, DWORD nHandle );
extern HRESULT fdx9_CreatePixelShader( IDirect3DDevice9 *pDev, const DWORD *pFunction, DWORD *pHandle );
extern HRESULT fdx9_SetPixelShader( IDirect3DDevice9 *pDev, DWORD nHandle );
extern HRESULT fdx9_DeletePixelShader( IDirect3DDevice9 *pDev, DWORD nHandle );
extern void    fdx9_ReleaseAllShaders( void );

// DX8 SetIndices carried the base vertex index; DX9 moved it to
// DrawIndexedPrimitive.
extern HRESULT fdx9_SetIndices( IDirect3DDevice9 *pDev, IDirect3DIndexBuffer9 *pIB, UINT nBaseVertexIndex );
extern HRESULT fdx9_DrawIndexedPrimitive( IDirect3DDevice9 *pDev, D3DPRIMITIVETYPE ePrimType, UINT nMinIndex, UINT nNumVerts, UINT nStartIndex, UINT nPrimCount );

// Dispatches DX8 stage states that became sampler states in DX9.
extern HRESULT fdx9_SetTextureStageState( IDirect3DDevice9 *pDev, DWORD nStage, D3DTEXTURESTAGESTATETYPE eType, DWORD nValue );

// PC option: when above 1, every bilinear minification filter the engine sets
// through fdx9_SetTextureStageState becomes anisotropic at this level (the
// caller clamps it to the device's MaxAnisotropy).
extern void fdx9_SetMaxAnisotropy( DWORD nMaxAnisotropy );

// DX8 CopyRects replacement (system<->video surface copies).
extern HRESULT fdx9_CopyRects( IDirect3DDevice9 *pDev, IDirect3DSurface9 *pSrc, const RECT *pSrcRects, UINT nRects, IDirect3DSurface9 *pDst, const POINT *pDstPoints );

// DX8 int zbias [0..16] -> DX9 float depth bias bit pattern.
extern DWORD fdx9_MapZBiasValue( DWORD nZBias );

// DX9 removed D3DSURFACE_DESC::Size; estimate a surface's byte size.
extern UINT fdx9_EstimateSurfaceSize( const D3DSURFACE_DESC *pDesc );

//////////////////////////////////////////////////////////////////////////////////////
// Same-name method macros for calls that only changed arity in DX9.
// (Function-like macros do not recursively expand, so e.g. CreateTexture
// expands once into the real 9-arg DX9 method.)
//////////////////////////////////////////////////////////////////////////////////////
#ifndef DX9SHIM_IMPLEMENTATION

#define CreateTexture(w,h,levels,usage,fmt,pool,pp) \
        CreateTexture(w,h,levels,usage,fmt,pool,pp,NULL)
#define CreateCubeTexture(edge,levels,usage,fmt,pool,pp) \
        CreateCubeTexture(edge,levels,usage,fmt,pool,pp,NULL)
#define CreateVolumeTexture(w,h,d,levels,usage,fmt,pool,pp) \
        CreateVolumeTexture(w,h,d,levels,usage,fmt,pool,pp,NULL)
#define CreateVertexBuffer(len,usage,fvf,pool,pp) \
        CreateVertexBuffer(len,usage,fvf,pool,pp,NULL)
#define CreateIndexBuffer(len,usage,fmt,pool,pp) \
        CreateIndexBuffer(len,usage,fmt,pool,pp,NULL)
#define CreateRenderTarget(w,h,fmt,ms,lockable,pp) \
        CreateRenderTarget(w,h,fmt,ms,0,lockable,pp,NULL)
#define CreateDepthStencilSurface(w,h,fmt,ms,pp) \
        CreateDepthStencilSurface(w,h,fmt,ms,0,TRUE,pp,NULL)
#define CreateImageSurface(w,h,fmt,pp) \
        CreateOffscreenPlainSurface(w,h,fmt,D3DPOOL_SYSTEMMEM,pp,NULL)
#define GetBackBuffer(idx,type,pp) \
        GetBackBuffer(0,idx,type,pp)
#define GetDisplayMode(pMode) \
        GetDisplayMode(0,pMode)
#define GetFrontBuffer(pSurf) \
        GetFrontBufferData(0,pSurf)
#define CheckDeviceMultiSampleType(adapter,devtype,fmt,windowed,mstype) \
        CheckDeviceMultiSampleType(adapter,devtype,fmt,windowed,mstype,NULL)
#define SetGammaRamp(flags,pRamp) \
        SetGammaRamp(0,flags,pRamp)
#define GetGammaRamp(pRamp) \
        GetGammaRamp(0,pRamp)
#define ResourceManagerDiscardBytes(n) \
        EvictManagedResources()
#define SetVertexShaderConstant(reg,pData,count) \
        SetVertexShaderConstantF((reg),(const float *)(pData),(count))
#define SetPixelShaderConstant(reg,pData,count) \
        SetPixelShaderConstantF((reg),(const float *)(pData),(count))
#define GetVertexShaderConstant(reg,pData,count) \
        GetVertexShaderConstantF((reg),(float *)(pData),(count))
// DX8 SetRenderTarget(pRT, pZS) -> DX9 split calls; shim helper keeps arity.
extern HRESULT fdx9_SetRenderTarget( IDirect3DDevice9 *pDev, IDirect3DSurface9 *pRT, IDirect3DSurface9 *pZS );

#endif // !DX9SHIM_IMPLEMENTATION

#endif // _DX9SHIM_D3D8_H_
