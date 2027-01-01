//////////////////////////////////////////////////////////////////////////////////////
// dx9shim.cpp - Implementation of the DX8-on-DX9 compatibility layer.
//////////////////////////////////////////////////////////////////////////////////////

#define DX9SHIM_IMPLEMENTATION 1

#include "d3d8.h"
#include "d3dx8math.h"
#include "d3dx8tex.h"
#include "xgraphics.h"

#include <string.h>

//////////////////////////////////////////////////////////////////////////////////////
// Shader handle tables
//////////////////////////////////////////////////////////////////////////////////////

#define DX9SHIM_MAX_VSHADERS  256
#define DX9SHIM_MAX_PSHADERS  256
#define DX9SHIM_HANDLE_BIT    0x80000000u

struct VShaderSlot_t
{
    IDirect3DVertexShader9      *pShader;   // NULL for decl-only handles
    IDirect3DVertexDeclaration9 *pDecl;
    BOOL                         bUsed;
};

struct PShaderSlot_t
{
    IDirect3DPixelShader9 *pShader;
    BOOL                   bUsed;
};

static VShaderSlot_t _aVShaders[DX9SHIM_MAX_VSHADERS];
static PShaderSlot_t _aPShaders[DX9SHIM_MAX_PSHADERS];

//////////////////////////////////////////////////////////////////////////////////////
// DX8 vertex declaration token stream -> D3DVERTEXELEMENT9[]
//////////////////////////////////////////////////////////////////////////////////////

// Canonical DX8 vertex input register -> DX9 usage/usage-index.
static const struct { BYTE nUsage; BYTE nUsageIndex; } _aRegToUsage[17] =
{
    { D3DDECLUSAGE_POSITION,     0 },   // D3DVSDE_POSITION
    { D3DDECLUSAGE_BLENDWEIGHT,  0 },   // D3DVSDE_BLENDWEIGHT
    { D3DDECLUSAGE_BLENDINDICES, 0 },   // D3DVSDE_BLENDINDICES
    { D3DDECLUSAGE_NORMAL,       0 },   // D3DVSDE_NORMAL
    { D3DDECLUSAGE_PSIZE,        0 },   // D3DVSDE_PSIZE
    { D3DDECLUSAGE_COLOR,        0 },   // D3DVSDE_DIFFUSE
    { D3DDECLUSAGE_COLOR,        1 },   // D3DVSDE_SPECULAR
    { D3DDECLUSAGE_TEXCOORD,     0 },   // D3DVSDE_TEXCOORD0
    { D3DDECLUSAGE_TEXCOORD,     1 },
    { D3DDECLUSAGE_TEXCOORD,     2 },
    { D3DDECLUSAGE_TEXCOORD,     3 },
    { D3DDECLUSAGE_TEXCOORD,     4 },
    { D3DDECLUSAGE_TEXCOORD,     5 },
    { D3DDECLUSAGE_TEXCOORD,     6 },
    { D3DDECLUSAGE_TEXCOORD,     7 },   // D3DVSDE_TEXCOORD7
    { D3DDECLUSAGE_POSITION,     1 },   // D3DVSDE_POSITION2
    { D3DDECLUSAGE_NORMAL,       1 },   // D3DVSDE_NORMAL2
};

static const struct { BYTE nDeclType; BYTE nSize; } _aVSDTypeMap[8] =
{
    { D3DDECLTYPE_FLOAT1,    4 },  // D3DVSDT_FLOAT1
    { D3DDECLTYPE_FLOAT2,    8 },  // D3DVSDT_FLOAT2
    { D3DDECLTYPE_FLOAT3,   12 },  // D3DVSDT_FLOAT3
    { D3DDECLTYPE_FLOAT4,   16 },  // D3DVSDT_FLOAT4
    { D3DDECLTYPE_D3DCOLOR,  4 },  // D3DVSDT_D3DCOLOR
    { D3DDECLTYPE_UBYTE4,    4 },  // D3DVSDT_UBYTE4
    { D3DDECLTYPE_SHORT2,    4 },  // D3DVSDT_SHORT2
    { D3DDECLTYPE_SHORT4,    8 },  // D3DVSDT_SHORT4
};

static HRESULT _ConvertDecl( const DWORD *pDecl8, D3DVERTEXELEMENT9 *pElem9, UINT nMaxElems, UINT *pnElems )
{
    UINT nElem = 0;
    WORD nStream = 0;
    WORD nOffset = 0;

    for ( const DWORD *pTok = pDecl8; *pTok != 0xFFFFFFFF; pTok++ )
    {
        DWORD nToken = *pTok;
        DWORD nTokenType = (nToken & D3DVSD_TOKENTYPEMASK) >> D3DVSD_TOKENTYPESHIFT;

        switch ( nTokenType )
        {
            case D3DVSD_TOKEN_NOP:
                break;

            case D3DVSD_TOKEN_STREAM:
                nStream = (WORD)(nToken & D3DVSD_STREAMNUMBERMASK);
                nOffset = 0;
                break;

            case D3DVSD_TOKEN_STREAMDATA:
                if ( nToken & 0x10000000 )
                {
                    // D3DVSD_SKIP
                    nOffset += (WORD)(4 * ((nToken & D3DVSD_SKIPCOUNTMASK) >> D3DVSD_SKIPCOUNTSHIFT));
                }
                else
                {
                    DWORD nReg  = (nToken & D3DVSD_VERTEXREGMASK) >> D3DVSD_VERTEXREGSHIFT;
                    DWORD nType = (nToken & D3DVSD_DATATYPEMASK) >> D3DVSD_DATATYPESHIFT;
                    if ( nReg > 16 || nType > 7 || nElem >= nMaxElems )
                    {
                        return E_FAIL;
                    }
                    pElem9[nElem].Stream     = nStream;
                    pElem9[nElem].Offset     = nOffset;
                    pElem9[nElem].Type       = _aVSDTypeMap[nType].nDeclType;
                    pElem9[nElem].Method     = D3DDECLMETHOD_DEFAULT;
                    pElem9[nElem].Usage      = _aRegToUsage[nReg].nUsage;
                    pElem9[nElem].UsageIndex = _aRegToUsage[nReg].nUsageIndex;
                    nOffset += _aVSDTypeMap[nType].nSize;
                    nElem++;
                }
                break;

            default:
                // Tessellator/const/ext tokens are not used by Fang2.
                return E_FAIL;
        }
    }

    D3DVERTEXELEMENT9 declEnd = D3DDECL_END();
    if ( nElem >= nMaxElems )
    {
        return E_FAIL;
    }
    pElem9[nElem] = declEnd;
    *pnElems = nElem;
    return D3D_OK;
}

//////////////////////////////////////////////////////////////////////////////////////
// Vertex shaders
//////////////////////////////////////////////////////////////////////////////////////

HRESULT fdx9_CreateVertexShader( IDirect3DDevice9 *pDev, const DWORD *pDeclaration, const DWORD *pFunction, DWORD *pHandle, DWORD Usage )
{
    (void)Usage;

    UINT nSlot;
    for ( nSlot = 0; nSlot < DX9SHIM_MAX_VSHADERS; nSlot++ )
    {
        if ( !_aVShaders[nSlot].bUsed ) break;
    }
    if ( nSlot == DX9SHIM_MAX_VSHADERS )
    {
        return E_OUTOFMEMORY;
    }

    D3DVERTEXELEMENT9 aElems[32];
    UINT nElems = 0;
    HRESULT hr = _ConvertDecl( pDeclaration, aElems, 32, &nElems );
    if ( FAILED( hr ) )
    {
        return hr;
    }

    IDirect3DVertexDeclaration9 *pDecl = NULL;
    hr = pDev->CreateVertexDeclaration( aElems, &pDecl );
    if ( FAILED( hr ) )
    {
        return hr;
    }

    IDirect3DVertexShader9 *pShader = NULL;
    if ( pFunction )
    {
        hr = pDev->CreateVertexShader( pFunction, &pShader );
        if ( FAILED( hr ) )
        {
            pDecl->Release();
            return hr;
        }
    }

    _aVShaders[nSlot].pShader = pShader;
    _aVShaders[nSlot].pDecl   = pDecl;
    _aVShaders[nSlot].bUsed   = TRUE;
    *pHandle = DX9SHIM_HANDLE_BIT | nSlot;
    return D3D_OK;
}

HRESULT fdx9_SetVertexShader( IDirect3DDevice9 *pDev, DWORD nHandle )
{
    if ( nHandle & DX9SHIM_HANDLE_BIT )
    {
        UINT nSlot = nHandle & ~DX9SHIM_HANDLE_BIT;
        if ( nSlot >= DX9SHIM_MAX_VSHADERS || !_aVShaders[nSlot].bUsed )
        {
            return D3DERR_INVALIDCALL;
        }
        HRESULT hr = pDev->SetVertexDeclaration( _aVShaders[nSlot].pDecl );
        if ( FAILED( hr ) )
        {
            return hr;
        }
        return pDev->SetVertexShader( _aVShaders[nSlot].pShader );
    }

    // Plain FVF code
    HRESULT hr = pDev->SetVertexShader( NULL );
    if ( FAILED( hr ) )
    {
        return hr;
    }
    return pDev->SetFVF( nHandle );
}

HRESULT fdx9_DeleteVertexShader( IDirect3DDevice9 *pDev, DWORD nHandle )
{
    (void)pDev;
    if ( !(nHandle & DX9SHIM_HANDLE_BIT) )
    {
        return D3D_OK;
    }
    UINT nSlot = nHandle & ~DX9SHIM_HANDLE_BIT;
    if ( nSlot >= DX9SHIM_MAX_VSHADERS || !_aVShaders[nSlot].bUsed )
    {
        return D3DERR_INVALIDCALL;
    }
    if ( _aVShaders[nSlot].pShader ) _aVShaders[nSlot].pShader->Release();
    if ( _aVShaders[nSlot].pDecl )   _aVShaders[nSlot].pDecl->Release();
    _aVShaders[nSlot].pShader = NULL;
    _aVShaders[nSlot].pDecl   = NULL;
    _aVShaders[nSlot].bUsed   = FALSE;
    return D3D_OK;
}

//////////////////////////////////////////////////////////////////////////////////////
// Pixel shaders
//////////////////////////////////////////////////////////////////////////////////////

HRESULT fdx9_CreatePixelShader( IDirect3DDevice9 *pDev, const DWORD *pFunction, DWORD *pHandle )
{
    if ( !pFunction )
    {
        return D3DERR_INVALIDCALL;
    }

    UINT nSlot;
    for ( nSlot = 0; nSlot < DX9SHIM_MAX_PSHADERS; nSlot++ )
    {
        if ( !_aPShaders[nSlot].bUsed ) break;
    }
    if ( nSlot == DX9SHIM_MAX_PSHADERS )
    {
        return E_OUTOFMEMORY;
    }

    IDirect3DPixelShader9 *pShader = NULL;
    HRESULT hr = pDev->CreatePixelShader( pFunction, &pShader );
    if ( FAILED( hr ) )
    {
        return hr;
    }

    _aPShaders[nSlot].pShader = pShader;
    _aPShaders[nSlot].bUsed   = TRUE;
    *pHandle = DX9SHIM_HANDLE_BIT | nSlot;
    return D3D_OK;
}

HRESULT fdx9_SetPixelShader( IDirect3DDevice9 *pDev, DWORD nHandle )
{
    if ( nHandle == 0 )
    {
        return pDev->SetPixelShader( NULL );
    }
    UINT nSlot = nHandle & ~DX9SHIM_HANDLE_BIT;
    if ( !(nHandle & DX9SHIM_HANDLE_BIT) || nSlot >= DX9SHIM_MAX_PSHADERS || !_aPShaders[nSlot].bUsed )
    {
        return D3DERR_INVALIDCALL;
    }
    return pDev->SetPixelShader( _aPShaders[nSlot].pShader );
}

HRESULT fdx9_DeletePixelShader( IDirect3DDevice9 *pDev, DWORD nHandle )
{
    (void)pDev;
    if ( !(nHandle & DX9SHIM_HANDLE_BIT) )
    {
        return D3D_OK;
    }
    UINT nSlot = nHandle & ~DX9SHIM_HANDLE_BIT;
    if ( nSlot >= DX9SHIM_MAX_PSHADERS || !_aPShaders[nSlot].bUsed )
    {
        return D3DERR_INVALIDCALL;
    }
    _aPShaders[nSlot].pShader->Release();
    _aPShaders[nSlot].pShader = NULL;
    _aPShaders[nSlot].bUsed   = FALSE;
    return D3D_OK;
}

void fdx9_ReleaseAllShaders( void )
{
    for ( UINT i = 0; i < DX9SHIM_MAX_VSHADERS; i++ )
    {
        if ( _aVShaders[i].bUsed )
        {
            if ( _aVShaders[i].pShader ) _aVShaders[i].pShader->Release();
            if ( _aVShaders[i].pDecl )   _aVShaders[i].pDecl->Release();
            _aVShaders[i].pShader = NULL;
            _aVShaders[i].pDecl   = NULL;
            _aVShaders[i].bUsed   = FALSE;
        }
    }
    for ( UINT i = 0; i < DX9SHIM_MAX_PSHADERS; i++ )
    {
        if ( _aPShaders[i].bUsed )
        {
            _aPShaders[i].pShader->Release();
            _aPShaders[i].pShader = NULL;
            _aPShaders[i].bUsed   = FALSE;
        }
    }
}

//////////////////////////////////////////////////////////////////////////////////////
// Indices / draw calls (base vertex index moved in DX9)
//////////////////////////////////////////////////////////////////////////////////////

static UINT _nBaseVertexIndex = 0;

HRESULT fdx9_SetIndices( IDirect3DDevice9 *pDev, IDirect3DIndexBuffer9 *pIB, UINT nBaseVertexIndex )
{
    _nBaseVertexIndex = nBaseVertexIndex;
    return pDev->SetIndices( pIB );
}

HRESULT fdx9_DrawIndexedPrimitive( IDirect3DDevice9 *pDev, D3DPRIMITIVETYPE ePrimType, UINT nMinIndex, UINT nNumVerts, UINT nStartIndex, UINT nPrimCount )
{
    return pDev->DrawIndexedPrimitive( ePrimType, _nBaseVertexIndex, nMinIndex, nNumVerts, nStartIndex, nPrimCount );
}

//////////////////////////////////////////////////////////////////////////////////////
// Texture stage state dispatch (DX8 stage states that became sampler states)
//////////////////////////////////////////////////////////////////////////////////////

static DWORD s_nMaxAnisotropy = 1;

void fdx9_SetMaxAnisotropy( DWORD nMaxAnisotropy )
{
    s_nMaxAnisotropy = ( nMaxAnisotropy > 1 ) ? nMaxAnisotropy : 1;
}

HRESULT fdx9_SetTextureStageState( IDirect3DDevice9 *pDev, DWORD nStage, D3DTEXTURESTAGESTATETYPE eType, DWORD nValue )
{
    if ( (DWORD)eType >= DX9SHIM_TSS_SAMPLER_BASE )
    {
        D3DSAMPLERSTATETYPE eSampler = (D3DSAMPLERSTATETYPE)((DWORD)eType - DX9SHIM_TSS_SAMPLER_BASE);

        if ( eSampler == D3DSAMP_MINFILTER && nValue == D3DTEXF_LINEAR && s_nMaxAnisotropy > 1 )
        {
            pDev->SetSamplerState( nStage, D3DSAMP_MAXANISOTROPY, s_nMaxAnisotropy );
            nValue = D3DTEXF_ANISOTROPIC;
        }
        return pDev->SetSamplerState( nStage, eSampler, nValue );
    }
    return pDev->SetTextureStageState( nStage, eType, nValue );
}

//////////////////////////////////////////////////////////////////////////////////////
// Render target (DX8 set both RT and depth-stencil in one call)
//////////////////////////////////////////////////////////////////////////////////////

HRESULT fdx9_SetRenderTarget( IDirect3DDevice9 *pDev, IDirect3DSurface9 *pRT, IDirect3DSurface9 *pZS )
{
    HRESULT hr = D3D_OK;
    if ( pRT )
    {
        hr = pDev->SetRenderTarget( 0, pRT );
        if ( FAILED( hr ) )
        {
            return hr;
        }
    }
    return pDev->SetDepthStencilSurface( pZS );
}

//////////////////////////////////////////////////////////////////////////////////////
// CopyRects replacement
//////////////////////////////////////////////////////////////////////////////////////

HRESULT fdx9_CopyRects( IDirect3DDevice9 *pDev, IDirect3DSurface9 *pSrc, const RECT *pSrcRects, UINT nRects, IDirect3DSurface9 *pDst, const POINT *pDstPoints )
{
    D3DSURFACE_DESC srcDesc, dstDesc;
    pSrc->GetDesc( &srcDesc );
    pDst->GetDesc( &dstDesc );

    if ( nRects == 0 )
    {
        // Whole-surface copy
        if ( srcDesc.Pool == D3DPOOL_SYSTEMMEM && dstDesc.Pool == D3DPOOL_DEFAULT )
        {
            return pDev->UpdateSurface( pSrc, NULL, pDst, NULL );
        }
        if ( srcDesc.Pool == D3DPOOL_DEFAULT && dstDesc.Pool == D3DPOOL_SYSTEMMEM )
        {
            return pDev->GetRenderTargetData( pSrc, pDst );
        }
        return pDev->StretchRect( pSrc, NULL, pDst, NULL, D3DTEXF_NONE );
    }

    for ( UINT i = 0; i < nRects; i++ )
    {
        RECT rcSrc = pSrcRects[i];
        POINT pt = pDstPoints ? pDstPoints[i] : POINT{ 0, 0 };
        if ( srcDesc.Pool == D3DPOOL_SYSTEMMEM && dstDesc.Pool == D3DPOOL_DEFAULT )
        {
            HRESULT hr = pDev->UpdateSurface( pSrc, &rcSrc, pDst, &pt );
            if ( FAILED( hr ) ) return hr;
        }
        else
        {
            RECT rcDst = { pt.x, pt.y, pt.x + (rcSrc.right - rcSrc.left), pt.y + (rcSrc.bottom - rcSrc.top) };
            HRESULT hr = pDev->StretchRect( pSrc, &rcSrc, pDst, &rcDst, D3DTEXF_NONE );
            if ( FAILED( hr ) ) return hr;
        }
    }
    return D3D_OK;
}

//////////////////////////////////////////////////////////////////////////////////////
// ZBias mapping (DX8 int 0..16 -> DX9 float depth bias)
//////////////////////////////////////////////////////////////////////////////////////

static UINT _BytesPerPixel( D3DFORMAT fmt );

UINT fdx9_EstimateSurfaceSize( const D3DSURFACE_DESC *pDesc )
{
    switch ( pDesc->Format )
    {
        case D3DFMT_DXT1:
            return ((pDesc->Width + 3) / 4) * ((pDesc->Height + 3) / 4) * 8;
        case D3DFMT_DXT2:
        case D3DFMT_DXT3:
        case D3DFMT_DXT4:
        case D3DFMT_DXT5:
            return ((pDesc->Width + 3) / 4) * ((pDesc->Height + 3) / 4) * 16;
        default:
        {
            UINT nBPP = _BytesPerPixel( pDesc->Format );
            if ( nBPP == 0 )
            {
                nBPP = 4;
            }
            return pDesc->Width * pDesc->Height * nBPP;
        }
    }
}

// DX8 int zbias [0..16] -> DX9 float depth bias bit pattern.
static DWORD _MapZBiasValue( DWORD nZBias )
{
    // Empirical factor used by d3d8-on-d3d9 wrappers: each DX8 zbias unit is
    // roughly one 16-bit depth LSB pushed toward the viewer.
    float fBias = (float)(int)nZBias * -0.000005f;
    DWORD nBits;
    memcpy( &nBits, &fBias, sizeof( nBits ) );
    return nBits;
}

HRESULT fdx9_SetRenderState( IDirect3DDevice9 *pDev, D3DRENDERSTATETYPE eState, DWORD nValue )
{
    if ( eState == D3DRS_ZBIAS )
    {
        nValue = _MapZBiasValue( nValue );
    }
    return pDev->SetRenderState( eState, nValue );
}

//////////////////////////////////////////////////////////////////////////////////////
// D3DX math
//////////////////////////////////////////////////////////////////////////////////////

D3DXMATRIX* D3DXMatrixMultiply( D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2 )
{
    D3DXMATRIX result;
    for ( int r = 0; r < 4; r++ )
    {
        for ( int c = 0; c < 4; c++ )
        {
            result.m[r][c] = pM1->m[r][0] * pM2->m[0][c]
                           + pM1->m[r][1] * pM2->m[1][c]
                           + pM1->m[r][2] * pM2->m[2][c]
                           + pM1->m[r][3] * pM2->m[3][c];
        }
    }
    *pOut = result;
    return pOut;
}

D3DXMATRIX* D3DXMatrixTranspose( D3DXMATRIX *pOut, const D3DXMATRIX *pM )
{
    D3DXMATRIX result;
    for ( int r = 0; r < 4; r++ )
    {
        for ( int c = 0; c < 4; c++ )
        {
            result.m[r][c] = pM->m[c][r];
        }
    }
    *pOut = result;
    return pOut;
}

D3DXMATRIX* D3DXMatrixInverse( D3DXMATRIX *pOut, float *pfDeterminant, const D3DXMATRIX *pM )
{
    // Full 4x4 inverse via cofactor expansion.
    const float *m = (const float *)&pM->_11;
    float inv[16];

    inv[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
    inv[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
    inv[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];
    inv[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
    inv[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11] - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
    inv[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10] + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];

    float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    if ( pfDeterminant )
    {
        *pfDeterminant = det;
    }
    if ( det == 0.0f )
    {
        return NULL;
    }

    float fInvDet = 1.0f / det;
    float *pOutF = (float *)&pOut->_11;
    for ( int i = 0; i < 16; i++ )
    {
        pOutF[i] = inv[i] * fInvDet;
    }
    return pOut;
}

D3DXVECTOR3* D3DXVec3Normalize( D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV )
{
    float fLenSq = pV->x*pV->x + pV->y*pV->y + pV->z*pV->z;
    if ( fLenSq > 0.0f )
    {
        float fInvLen = 1.0f / sqrtf( fLenSq );
        pOut->x = pV->x * fInvLen;
        pOut->y = pV->y * fInvLen;
        pOut->z = pV->z * fInvLen;
    }
    else
    {
        pOut->x = pOut->y = pOut->z = 0.0f;
    }
    return pOut;
}

//////////////////////////////////////////////////////////////////////////////////////
// D3DX texture helpers
//////////////////////////////////////////////////////////////////////////////////////

static UINT _BytesPerPixel( D3DFORMAT fmt )
{
    switch ( fmt )
    {
        case D3DFMT_A8:
        case D3DFMT_L8:
        case D3DFMT_P8:
            return 1;
        case D3DFMT_R5G6B5:
        case D3DFMT_X1R5G5B5:
        case D3DFMT_A1R5G5B5:
        case D3DFMT_A4R4G4B4:
        case D3DFMT_A8L8:
        case D3DFMT_V8U8:
        case D3DFMT_L6V5U5:
        case D3DFMT_R16F:
        case D3DFMT_D16:
            return 2;
        case D3DFMT_R8G8B8:
            return 3;
        case D3DFMT_A8R8G8B8:
        case D3DFMT_X8R8G8B8:
        case D3DFMT_A8B8G8R8:
        case D3DFMT_X8B8G8R8:
        case D3DFMT_Q8W8V8U8:
        case D3DFMT_X8L8V8U8:
        case D3DFMT_G16R16:
        case D3DFMT_R32F:
        case D3DFMT_G16R16F:
            return 4;
        default:
            return 0;
    }
}

HRESULT D3DXLoadSurfaceFromMemory(
    IDirect3DSurface9 *pDestSurface,
    const PALETTEENTRY *pDestPalette,
    const RECT        *pDestRect,
    const void        *pSrcMemory,
    D3DFORMAT          SrcFormat,
    UINT               SrcPitch,
    const PALETTEENTRY *pSrcPalette,
    const RECT        *pSrcRect,
    DWORD              Filter,
    D3DCOLOR           ColorKey )
{
    (void)pDestPalette; (void)pSrcPalette; (void)Filter; (void)ColorKey;

    if ( !pDestSurface || !pSrcMemory || !pSrcRect )
    {
        return D3DERR_INVALIDCALL;
    }

    D3DSURFACE_DESC desc;
    HRESULT hr = pDestSurface->GetDesc( &desc );
    if ( FAILED( hr ) )
    {
        return hr;
    }

    // Same-format non-scaled copies only. This covers Fang2's usage (it always
    // matches formats and passes D3DX_FILTER_NONE/POINT with equal rects).
    if ( desc.Format != SrcFormat )
    {
        return E_NOTIMPL;
    }

    LONG nWidth  = pSrcRect->right - pSrcRect->left;
    LONG nHeight = pSrcRect->bottom - pSrcRect->top;
    if ( pDestRect )
    {
        if ( (pDestRect->right - pDestRect->left) != nWidth ||
             (pDestRect->bottom - pDestRect->top) != nHeight )
        {
            return E_NOTIMPL;   // no scaling support
        }
    }

    UINT nBPP = _BytesPerPixel( SrcFormat );
    if ( nBPP == 0 )
    {
        return E_NOTIMPL;
    }

    RECT rcLock;
    rcLock.left   = pDestRect ? pDestRect->left : 0;
    rcLock.top    = pDestRect ? pDestRect->top : 0;
    rcLock.right  = rcLock.left + nWidth;
    rcLock.bottom = rcLock.top + nHeight;

    D3DLOCKED_RECT lr;
    hr = pDestSurface->LockRect( &lr, &rcLock, 0 );
    if ( FAILED( hr ) )
    {
        return hr;
    }

    const BYTE *pSrcRow = (const BYTE *)pSrcMemory + pSrcRect->top * SrcPitch + pSrcRect->left * nBPP;
    BYTE *pDstRow = (BYTE *)lr.pBits;
    UINT nRowBytes = nWidth * nBPP;
    for ( LONG y = 0; y < nHeight; y++ )
    {
        memcpy( pDstRow, pSrcRow, nRowBytes );
        pSrcRow += SrcPitch;
        pDstRow += lr.Pitch;
    }

    pDestSurface->UnlockRect();
    return D3D_OK;
}

HRESULT D3DXCreateCubeTexture(
    IDirect3DDevice9  *pDevice,
    UINT               Size,
    UINT               MipLevels,
    DWORD              Usage,
    D3DFORMAT          Format,
    D3DPOOL            Pool,
    IDirect3DCubeTexture9 **ppCubeTexture )
{
    if ( MipLevels == D3DX_DEFAULT )
    {
        MipLevels = 0; // full chain
    }
    return pDevice->CreateCubeTexture( Size, MipLevels, Usage, Format, Pool, ppCubeTexture, NULL );
}

//////////////////////////////////////////////////////////////////////////////////////
// XGUnswizzleRect (Morton/Z-order -> linear)
//////////////////////////////////////////////////////////////////////////////////////

// Expands a 16-bit value so its bits occupy even positions (Morton interleave).
static DWORD _MortonSpread( DWORD n )
{
    n &= 0x0000FFFF;
    n = (n | (n << 8)) & 0x00FF00FF;
    n = (n | (n << 4)) & 0x0F0F0F0F;
    n = (n | (n << 2)) & 0x33333333;
    n = (n | (n << 1)) & 0x55555555;
    return n;
}

void WINAPI XGUnswizzleRect(
    LPCVOID pSource, DWORD Width, DWORD Height, const RECT *pRect,
    LPVOID pDest, DWORD Pitch, const POINT *pPoint, DWORD BytesPerPixel )
{
    if ( Pitch == 0 )
    {
        Pitch = Width * BytesPerPixel;
    }

    LONG nLeft   = pRect ? pRect->left : 0;
    LONG nTop    = pRect ? pRect->top : 0;
    LONG nRight  = pRect ? pRect->right : (LONG)Width;
    LONG nBottom = pRect ? pRect->bottom : (LONG)Height;
    LONG nDstX   = pPoint ? pPoint->x : 0;
    LONG nDstY   = pPoint ? pPoint->y : 0;

    const BYTE *pSrc = (const BYTE *)pSource;
    BYTE *pDst = (BYTE *)pDest;

    // For non-square textures, the swizzle interleaves only up to the smaller
    // dimension's bit count; remaining bits of the larger dimension are linear
    // above the interleaved bits.
    DWORD nLog2W = 0, nLog2H = 0;
    while ( (1u << nLog2W) < Width )  nLog2W++;
    while ( (1u << nLog2H) < Height ) nLog2H++;
    DWORD nMinLog2 = nLog2W < nLog2H ? nLog2W : nLog2H;
    DWORD nInterleaveMask = (1u << nMinLog2) - 1;

    for ( LONG y = nTop; y < nBottom; y++ )
    {
        DWORD nYLow  = (DWORD)y & nInterleaveMask;
        DWORD nYHigh = (DWORD)y & ~nInterleaveMask;
        BYTE *pDstRow = pDst + (nDstY + (y - nTop)) * Pitch + nDstX * BytesPerPixel;

        for ( LONG x = nLeft; x < nRight; x++ )
        {
            DWORD nXLow  = (DWORD)x & nInterleaveMask;
            DWORD nXHigh = (DWORD)x & ~nInterleaveMask;

            // Morton-interleave the low bits; the larger dimension's high bits
            // shift up past the interleaved region.
            DWORD nSwizzled = _MortonSpread( nXLow ) | (_MortonSpread( nYLow ) << 1);
            if ( nLog2W > nLog2H )
            {
                nSwizzled |= nXHigh << nMinLog2;    // extra X bits above pairs
            }
            else if ( nLog2H > nLog2W )
            {
                nSwizzled |= nYHigh << nMinLog2;    // extra Y bits above pairs
            }

            const BYTE *pTexel = pSrc + nSwizzled * BytesPerPixel;
            BYTE *pOut = pDstRow + (x - nLeft) * BytesPerPixel;
            switch ( BytesPerPixel )
            {
                case 1: *pOut = *pTexel; break;
                case 2: *(WORD *)pOut = *(const WORD *)pTexel; break;
                case 4: *(DWORD *)pOut = *(const DWORD *)pTexel; break;
                default: memcpy( pOut, pTexel, BytesPerPixel ); break;
            }
        }
    }
}
