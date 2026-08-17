# gen_shaders.ps1 - Builds shasm and regenerates all compiled-shader headers
# for the Windows renderer (replaces the original nvasm custom build steps).
#
# Outputs (all generated, gitignored):
#   Lib\Fang2\dx\CompiledPShader<name>.h  from <name>.nvp  (symbol dw<Name>PixelShader)
#   Lib\Fang2\dx\CompiledVShader<name>.h  from <name>.nvv  (symbol dw<Name>VertexShader)
#   Lib\Fang2\dx\win\fdxsh_psprite.cvs    from fdxsh_psprite.vsh

$ErrorActionPreference = 'Stop'
$srcRoot = Split-Path -Parent $PSScriptRoot          # ...\src
$dxDir   = Join-Path $srcRoot 'Lib\Fang2\dx'
$shasmDir = Join-Path $srcRoot 'port\shasm'
$shasmExe = Join-Path $shasmDir 'shasm.exe'

# Build shasm if needed
$srcCpp = Join-Path $shasmDir 'shasm.cpp'
if ( -not (Test-Path $shasmExe) -or (Get-Item $srcCpp).LastWriteTime -gt (Get-Item $shasmExe).LastWriteTime ) {
    $vsDevCmd = 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat'
    Write-Host 'Building shasm...'
    cmd /c "`"$vsDevCmd`" -arch=x86 -no_logo && cl /nologo /O2 /EHsc `"$srcCpp`" /Fe:`"$shasmExe`" /Fo:`"$shasmDir\shasm.obj`""
    if ( $LASTEXITCODE -ne 0 ) { throw 'shasm build failed' }
}

function Get-Symbol([string]$base, [string]$kind) {
    $cap = $base.Substring(0,1).ToUpper() + $base.Substring(1)
    return "dw$cap$kind"
}

$fail = 0
Get-ChildItem "$dxDir\*.nvp" | ForEach-Object {
    $base = $_.BaseName
    $out = Join-Path $dxDir "CompiledPShader$base.h"
    & $shasmExe $_.FullName $out (Get-Symbol $base 'PixelShader') | Out-Null
    if ( $LASTEXITCODE -ne 0 ) { Write-Warning "FAILED: $($_.Name)"; $script:fail++ }
}
Get-ChildItem "$dxDir\*.nvv" | ForEach-Object {
    $base = $_.BaseName
    $out = Join-Path $dxDir "CompiledVShader$base.h"
    & $shasmExe $_.FullName $out (Get-Symbol $base 'VertexShader') | Out-Null
    if ( $LASTEXITCODE -ne 0 ) { Write-Warning "FAILED: $($_.Name)"; $script:fail++ }
}

New-Item -ItemType Directory -Force (Join-Path $dxDir 'win') | Out-Null
& $shasmExe (Join-Path $dxDir 'fdxsh_psprite.vsh') (Join-Path $dxDir 'win\fdxsh_psprite.cvs') 'dwFdxsh_pspriteVertexShader' | Out-Null
if ( $LASTEXITCODE -ne 0 ) { Write-Warning 'FAILED: fdxsh_psprite.vsh'; $fail++ }

$nvp = (Get-ChildItem "$dxDir\*.nvp").Count
$nvv = (Get-ChildItem "$dxDir\*.nvv").Count
Write-Host "Done: $nvp pixel + $nvv vertex shaders + psprite.cvs, $fail failures."
if ( $fail -gt 0 ) { exit 1 }
