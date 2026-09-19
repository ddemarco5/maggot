# Regenerates src\msvc\*.vcxproj from the *_src.txt lists with genvcx.ps1.
# Edit a list (or the settings below) and run this rather than editing a
# vcxproj by hand. Paths in the lists and settings are relative to src\msvc\.
#
#   powershell -ExecutionPolicy Bypass -File src\port\projgen\regen.ps1
param(
    [string]$OutDir = (Join-Path $PSScriptRoot '..\..\msvc')
)
$gen = Join-Path $PSScriptRoot 'genvcx.ps1'
$OutDir = (Resolve-Path $OutDir).Path

& $gen -Out (Join-Path $OutDir 'fang2win.vcxproj') -Guid '5A010001-0000-4000-8000-000000000001' -Type lib `
    -Defines '_AFXDLL' `
    -Includes '..\Lib\Fang2;..\Lib\SmallAMX;..\Lib\Bink;..\port\dx9shim;..\port\openal\include' `
    -SrcList (Join-Path $PSScriptRoot 'fang2win_src.txt')

& $gen -Out (Join-Path $OutDir 'smallamx.vcxproj') -Guid '5A010002-0000-4000-8000-000000000002' -Type lib `
    -Includes '..\Lib\SmallAMX' `
    -SrcList (Join-Path $PSScriptRoot 'smallamx_src.txt')

& $gen -Out (Join-Path $OutDir 'ma_win.vcxproj') -Guid '5A010003-0000-4000-8000-000000000003' -Type exe -Mfc `
    -Defines '_AFXDLL' `
    -Includes '..\App\ma;..\Lib\Fang2;..\Lib\SmallAMX;..\port\dx9shim' `
    -Libs 'fang2win.lib;smallamx.lib;d3d9.lib;dinput8.lib;dxguid.lib;winmm.lib;dsound.lib;msacm32.lib;ws2_32.lib;binkw32.lib' `
    -LibDirs '$(SolutionDir)..\..\build\$(Configuration);..\Lib\Bink;..\App\ma\win' `
    -Rc '..\App\ma\win\ma_win.rc' `
    -SrcList (Join-Path $PSScriptRoot 'ma_win_src.txt')
