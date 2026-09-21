# validate_shaders.ps1 - Runs every compiled shader header through the real
# Direct3D 9 runtime, the way the game creates them at startup (dx9shim.cpp
# fdx9_CreateVertexShader / fdx9_CreatePixelShader call the device directly).
#
# shasm only assembles; it does not know which instruction forms a ps.1.1 or
# vs.1.1 validator accepts (source swizzles, co-issue, register limits). A
# shader the runtime rejects fails silently in game - the surface just draws
# with whatever shader was bound before. Run gen_shaders.ps1 first.
#
#   powershell -ExecutionPolicy Bypass -File port\shasm\validate_shaders.ps1

$ErrorActionPreference = 'Stop'
$srcRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)   # ...\src
$dxDir   = Join-Path $srcRoot 'Lib\Fang2\dx'
$work    = Join-Path $env:TEMP 'ma_shvalidate'
New-Item -ItemType Directory -Force $work | Out-Null

$headers = Get-ChildItem "$dxDir\Compiled*Shaderfdx8*.h"
$cpp = New-Object System.Text.StringBuilder
[void]$cpp.AppendLine('#include <windows.h>')
[void]$cpp.AppendLine('#include <d3d9.h>')
[void]$cpp.AppendLine('#include <stdio.h>')
foreach ( $h in $headers ) { [void]$cpp.AppendLine("#include `"$($h.FullName)`"") }
[void]$cpp.AppendLine('struct Entry { const char *pszName; const DWORD *pTokens; int bPixel; };')
[void]$cpp.AppendLine('static const Entry aEntries[] = {')
foreach ( $h in $headers ) {
    $sym = (Select-String -Path $h.FullName -Pattern 'static const DWORD (\w+)\[\]').Matches[0].Groups[1].Value
    $isPixel = if ( $h.Name -like 'CompiledPShader*' ) { 1 } else { 0 }
    [void]$cpp.AppendLine("    { `"$($h.BaseName)`", $sym, $isPixel },")
}
[void]$cpp.AppendLine('};')
[void]$cpp.AppendLine(@'
int main()
{
    HWND hWnd = CreateWindowA( "STATIC", "shvalidate", WS_OVERLAPPED, 0, 0, 64, 64, NULL, NULL, NULL, NULL );
    IDirect3D9 *pD3D = Direct3DCreate9( D3D_SDK_VERSION );
    if ( !pD3D ) { printf( "Direct3DCreate9 failed\n" ); return 2; }
    D3DPRESENT_PARAMETERS pp = {};
    pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.BackBufferFormat = D3DFMT_UNKNOWN;
    pp.BackBufferWidth = 64; pp.BackBufferHeight = 64; pp.hDeviceWindow = hWnd;
    IDirect3DDevice9 *pDev = NULL;
    HRESULT hr = pD3D->CreateDevice( D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &pDev );
    if ( FAILED( hr ) ) { printf( "CreateDevice failed 0x%08lx\n", hr ); return 2; }
    int nFail = 0, nCount = (int)( sizeof( aEntries ) / sizeof( aEntries[0] ) );
    for ( int i = 0; i < nCount; i++ ) {
        if ( aEntries[i].bPixel ) {
            IDirect3DPixelShader9 *p = NULL;
            hr = pDev->CreatePixelShader( aEntries[i].pTokens, &p );
            if ( p ) p->Release();
        } else {
            IDirect3DVertexShader9 *p = NULL;
            hr = pDev->CreateVertexShader( aEntries[i].pTokens, &p );
            if ( p ) p->Release();
        }
        if ( FAILED( hr ) ) { printf( "REJECTED 0x%08lx  %s\n", hr, aEntries[i].pszName ); nFail++; }
    }
    printf( "%d of %d shaders accepted by the D3D9 runtime\n", nCount - nFail, nCount );
    pDev->Release(); pD3D->Release(); DestroyWindow( hWnd );
    return nFail ? 1 : 0;
}
'@)
$cppPath = Join-Path $work 'shvalidate.cpp'
[System.IO.File]::WriteAllText( $cppPath, $cpp.ToString() )

$vsDevCmd = 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat'
$exe = Join-Path $work 'shvalidate.exe'
cmd /c "`"$vsDevCmd`" -arch=x86 -no_logo && cl /nologo /EHsc /W0 `"$cppPath`" /Fe:`"$exe`" /Fo:`"$work\shvalidate.obj`" d3d9.lib user32.lib >nul"
if ( $LASTEXITCODE -ne 0 ) { throw 'shvalidate build failed' }
& $exe
exit $LASTEXITCODE
