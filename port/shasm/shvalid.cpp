//////////////////////////////////////////////////////////////////////////////////////
// shvalid.cpp - Validates shasm output against the real D3D9 runtime.
//
// Parses every Compiled[PV]Shader*.h in a directory, calls
// CreateVertexShader/CreatePixelShader on a NULLREF device, and reports
// failures. For a failing vertex shader, retries progressively longer
// instruction prefixes to pinpoint the first rejected instruction.
//
// Usage: shvalid <dir-with-generated-headers>
//////////////////////////////////////////////////////////////////////////////////////

#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

static bool _LoadTokens( const char *pszPath, std::vector<DWORD> &aTokens )
{
    FILE *pFile = fopen( pszPath, "rt" );
    if ( !pFile ) return false;
    char szLine[1024];
    while ( fgets( szLine, sizeof( szLine ), pFile ) )
    {
        const char *psz = szLine;
        while ( (psz = strstr( psz, "0x" )) != NULL )
        {
            aTokens.push_back( (DWORD)strtoul( psz, NULL, 16 ) );
            psz += 2;
        }
    }
    fclose( pFile );
    return !aTokens.empty();
}

// Returns token offsets of non-dcl instruction starts (after version + dcls).
static void _FindInstrStarts( const std::vector<DWORD> &aTokens, std::vector<size_t> &aStarts )
{
    size_t i = 1;   // skip version
    while ( i < aTokens.size() && aTokens[i] != 0x0000FFFF )
    {
        DWORD nOp = aTokens[i] & 0xFFFF;
        if ( nOp != 31 /*DCL*/ )
        {
            aStarts.push_back( i );
        }
        i++;
        if ( nOp == 81 /*DEF*/ )
        {
            i += 5;
        }
        else
        {
            while ( i < aTokens.size() && (aTokens[i] & 0x80000000) )
            {
                i++;
            }
        }
    }
}

int main( int argc, char **argv )
{
    if ( argc != 2 )
    {
        fprintf( stderr, "usage: shvalid <dir>\n" );
        return 1;
    }

    IDirect3D9 *pD3D = Direct3DCreate9( D3D_SDK_VERSION );
    if ( !pD3D )
    {
        fprintf( stderr, "Direct3DCreate9 failed\n" );
        return 1;
    }

    D3DPRESENT_PARAMETERS pp;
    memset( &pp, 0, sizeof( pp ) );
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_UNKNOWN;
    pp.hDeviceWindow = GetDesktopWindow();

    IDirect3DDevice9 *pDev = NULL;
    HRESULT hr = pD3D->CreateDevice( D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL,
                                     GetDesktopWindow(),
                                     D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE,
                                     &pp, &pDev );
    if ( FAILED( hr ) )
    {
        fprintf( stderr, "CreateDevice failed 0x%08lx\n", hr );
        return 1;
    }

    char szPattern[MAX_PATH];
    int nFail = 0, nTotal = 0;

    // The point-sprite vertex shader lives in win\fdxsh_psprite.cvs.
    {
        char szCvs[MAX_PATH];
        sprintf( szCvs, "%s\\win\\fdxsh_psprite.cvs", argv[1] );
        std::vector<DWORD> aTokens;
        if ( _LoadTokens( szCvs, aTokens ) )
        {
            nTotal++;
            IDirect3DVertexShader9 *pVS = NULL;
            HRESULT hrCvs = pDev->CreateVertexShader( &aTokens[0], &pVS );
            if ( pVS ) pVS->Release();
            if ( FAILED( hrCvs ) )
            {
                nFail++;
                printf( "FAIL 0x%08lx  fdxsh_psprite.cvs\n", hrCvs );
            }
        }
    }

    for ( int nKind = 0; nKind < 2; nKind++ )
    {
        sprintf( szPattern, "%s\\Compiled%sShader*.h", argv[1], nKind ? "P" : "V" );
        WIN32_FIND_DATAA Find;
        HANDLE hFind = FindFirstFileA( szPattern, &Find );
        if ( hFind == INVALID_HANDLE_VALUE ) continue;
        do
        {
            char szFile[MAX_PATH];
            sprintf( szFile, "%s\\%s", argv[1], Find.cFileName );
            std::vector<DWORD> aTokens;
            if ( !_LoadTokens( szFile, aTokens ) ) continue;
            nTotal++;

            HRESULT hrCreate;
            if ( nKind )
            {
                IDirect3DPixelShader9 *pPS = NULL;
                hrCreate = pDev->CreatePixelShader( &aTokens[0], &pPS );
                if ( pPS ) pPS->Release();
            }
            else
            {
                IDirect3DVertexShader9 *pVS = NULL;
                hrCreate = pDev->CreateVertexShader( &aTokens[0], &pVS );
                if ( pVS ) pVS->Release();
            }

            if ( FAILED( hrCreate ) )
            {
                nFail++;
                printf( "FAIL 0x%08lx  %s\n", hrCreate, Find.cFileName );

                // Bisect: find the first instruction whose inclusion fails.
                std::vector<size_t> aStarts;
                _FindInstrStarts( aTokens, aStarts );
                for ( size_t nCount = 1; nCount <= aStarts.size(); nCount++ )
                {
                    size_t nEnd = (nCount < aStarts.size()) ? aStarts[nCount] : aTokens.size() - 1;
                    std::vector<DWORD> aPrefix( aTokens.begin(), aTokens.begin() + nEnd );
                    aPrefix.push_back( 0x0000FFFF );
                    HRESULT hrPfx;
                    if ( nKind )
                    {
                        IDirect3DPixelShader9 *pPS = NULL;
                        hrPfx = pDev->CreatePixelShader( &aPrefix[0], &pPS );
                        if ( pPS ) pPS->Release();
                    }
                    else
                    {
                        IDirect3DVertexShader9 *pVS = NULL;
                        hrPfx = pDev->CreateVertexShader( &aPrefix[0], &pVS );
                        if ( pVS ) pVS->Release();
                    }
                    if ( FAILED( hrPfx ) )
                    {
                        size_t nTok = aStarts[nCount - 1];
                        printf( "      first failing instruction #%u at token %u: 0x%08lx",
                                (unsigned)nCount, (unsigned)nTok, aTokens[nTok] );
                        for ( size_t j = nTok + 1; j < aTokens.size() && (aTokens[j] & 0x80000000); j++ )
                        {
                            printf( " 0x%08lx", aTokens[j] );
                        }
                        printf( "\n" );
                        break;
                    }
                }
            }
        } while ( FindNextFileA( hFind, &Find ) );
        FindClose( hFind );
    }

    printf( "%d/%d shaders failed validation\n", nFail, nTotal );
    pDev->Release();
    pD3D->Release();
    return nFail ? 1 : 0;
}
