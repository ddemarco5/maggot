# validate_shaders.ps1 - Builds shvalid.cpp and runs it over the generated
# shader headers: every Compiled[PV]Shader*.h (plus win\fdxsh_psprite.cvs)
# goes through CreateVertexShader/CreatePixelShader on a real D3D9 runtime,
# and a rejected vertex shader is narrowed to its first failing instruction.
#
# shasm only assembles; which instruction forms a ps.1.1/vs.1.1 validator
# accepts is only known when a device creates the shader, and the game does
# that at startup with no visible failure. Run after gen_shaders.ps1:
#
#   powershell -ExecutionPolicy Bypass -File port\shasm\validate_shaders.ps1

$ErrorActionPreference = 'Stop'
$srcRoot  = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)   # ...\src
$dxDir    = Join-Path $srcRoot 'Lib\Fang2\dx'
$shasmDir = $PSScriptRoot
$srcCpp   = Join-Path $shasmDir 'shvalid.cpp'
$exe      = Join-Path $shasmDir 'shvalid.exe'

if ( -not (Test-Path $exe) -or (Get-Item $srcCpp).LastWriteTime -gt (Get-Item $exe).LastWriteTime ) {
    $vsDevCmd = 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat'
    Write-Host 'Building shvalid...'
    cmd /c "`"$vsDevCmd`" -arch=x86 -no_logo && cl /nologo /O2 /EHsc `"$srcCpp`" /Fe:`"$exe`" /Fo:`"$shasmDir\shvalid.obj`" d3d9.lib user32.lib >nul"
    if ( $LASTEXITCODE -ne 0 ) { throw 'shvalid build failed' }
}
& $exe $dxDir
exit $LASTEXITCODE
