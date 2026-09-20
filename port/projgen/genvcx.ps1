param(
    [string]$Defines,
    [string]$Out,
    [string]$Guid,
    [string]$Type,        # lib | exe
    [string]$Includes,
    [string]$SrcList,
    [string]$Libs,
    [string]$LibDirs,
    [string]$Rc,
    [switch]$Mfc
)
$cfgType = if ($Type -eq 'lib') { 'StaticLibrary' } else { 'Application' }
$mfcLine = if ($Mfc) { "    <UseOfMfc>Dynamic</UseOfMfc>`r`n" } else { "" }

$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine('<?xml version="1.0" encoding="utf-8"?>')
[void]$sb.AppendLine('<Project DefaultTargets="Build" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">')
[void]$sb.AppendLine('  <ItemGroup Label="ProjectConfigurations">')
foreach ($cfg in 'Debug','Release') {
    [void]$sb.AppendLine("    <ProjectConfiguration Include=`"$cfg|Win32`">")
    [void]$sb.AppendLine("      <Configuration>$cfg</Configuration>")
    [void]$sb.AppendLine('      <Platform>Win32</Platform>')
    [void]$sb.AppendLine('    </ProjectConfiguration>')
}
[void]$sb.AppendLine('  </ItemGroup>')
[void]$sb.AppendLine('  <PropertyGroup Label="Globals">')
[void]$sb.AppendLine("    <ProjectGuid>{$Guid}</ProjectGuid>")
[void]$sb.AppendLine('    <Keyword>Win32Proj</Keyword>')
[void]$sb.AppendLine('    <WindowsTargetPlatformVersion>10.0</WindowsTargetPlatformVersion>')
[void]$sb.AppendLine('  </PropertyGroup>')
[void]$sb.AppendLine('  <Import Project="$(VCTargetsPath)\Microsoft.Cpp.Default.props" />')
[void]$sb.AppendLine('  <PropertyGroup Label="Configuration">')
[void]$sb.AppendLine("    <ConfigurationType>$cfgType</ConfigurationType>")
[void]$sb.AppendLine('    <PlatformToolset>v143</PlatformToolset>')
[void]$sb.AppendLine('    <CharacterSet>MultiByte</CharacterSet>')
if ($mfcLine) { [void]$sb.Append($mfcLine) }
[void]$sb.AppendLine('  </PropertyGroup>')
[void]$sb.AppendLine('  <PropertyGroup Condition="''$(Configuration)''==''Debug''" Label="Configuration">')
[void]$sb.AppendLine('    <UseDebugLibraries>true</UseDebugLibraries>')
[void]$sb.AppendLine('  </PropertyGroup>')
[void]$sb.AppendLine('  <PropertyGroup Condition="''$(Configuration)''==''Release''" Label="Configuration">')
[void]$sb.AppendLine('    <UseDebugLibraries>false</UseDebugLibraries>')
[void]$sb.AppendLine('  </PropertyGroup>')
[void]$sb.AppendLine('  <Import Project="$(VCTargetsPath)\Microsoft.Cpp.props" />')
[void]$sb.AppendLine('  <PropertyGroup>')
# Build output goes to the top-level build\ folder described in PORT_PLAN §8
# (SolutionDir is src\msvc\, so ..\.. is the project root).
[void]$sb.AppendLine('    <OutDir>$(SolutionDir)..\..\build\$(Configuration)\</OutDir>')
[void]$sb.AppendLine('    <IntDir>$(SolutionDir)..\..\build\obj\$(ProjectName)\$(Configuration)\</IntDir>')
[void]$sb.AppendLine('  </PropertyGroup>')
[void]$sb.AppendLine('  <ItemDefinitionGroup>')
[void]$sb.AppendLine('    <ClCompile>')
[void]$sb.AppendLine('      <WarningLevel>Level3</WarningLevel>')
[void]$sb.AppendLine("      <AdditionalIncludeDirectories>$Includes;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>")
[void]$sb.AppendLine('      <ExceptionHandling>false</ExceptionHandling>')
[void]$sb.AppendLine('      <ConformanceMode>false</ConformanceMode>')
[void]$sb.AppendLine('      <TreatWChar_tAsBuiltInType>false</TreatWChar_tAsBuiltInType>')
[void]$sb.AppendLine('      <PrecompiledHeader>NotUsing</PrecompiledHeader>')
[void]$sb.AppendLine('      <MultiProcessorCompilation>true</MultiProcessorCompilation>')
[void]$sb.AppendLine('      <DebugInformationFormat>ProgramDatabase</DebugInformationFormat>')
[void]$sb.AppendLine('    </ClCompile>')
[void]$sb.AppendLine('    <Link>')
[void]$sb.AppendLine('      <SubSystem>Windows</SubSystem>')
[void]$sb.AppendLine('      <GenerateDebugInformation>true</GenerateDebugInformation>')
# The 2003-era static libs in the tree (Intel JPEG, Bink) carry no SAFESEH
# metadata, which the Release link would otherwise reject.
[void]$sb.AppendLine('      <ImageHasSafeExceptionHandlers>false</ImageHasSafeExceptionHandlers>')
if ($Libs)    { [void]$sb.AppendLine("      <AdditionalDependencies>$Libs;%(AdditionalDependencies)</AdditionalDependencies>") }
if ($LibDirs) { [void]$sb.AppendLine("      <AdditionalLibraryDirectories>$LibDirs;%(AdditionalLibraryDirectories)</AdditionalLibraryDirectories>") }
[void]$sb.AppendLine('    </Link>')
if ($Type -eq 'exe') {
    # Keep the game's runtime files beside the executable: Bink for movies,
    # OpenAL Soft for sound (loaded at run time, see port\openal\README.md),
    # and data\ for the port's own art (the menu's Quit row - see
    # port\menuart\quitword.py).
    [void]$sb.AppendLine('    <PostBuildEvent>')
    # xcopy /I makes data\ when it is missing; "if not exist ... mkdir && copy"
    # does not, because the && binds to the if and the copy is then skipped
    # whenever the folder is already there.
    [void]$sb.AppendLine('      <Command>copy /Y "$(ProjectDir)..\App\pasm2\binkw32.dll" "$(OutDir)" &gt;nul &amp;&amp; copy /Y "$(ProjectDir)..\port\openal\bin\Win32\soft_oal.dll" "$(OutDir)" &gt;nul &amp;&amp; xcopy /Y /I /Q "$(ProjectDir)..\port\menuart\quitword.tga" "$(OutDir)data\" &gt;nul</Command>')
    [void]$sb.AppendLine('      <Message>Staging binkw32.dll, soft_oal.dll and data\</Message>')
    [void]$sb.AppendLine('    </PostBuildEvent>')
}
if ($Mfc) {
    [void]$sb.AppendLine('    <ResourceCompile>')
    [void]$sb.AppendLine('      <PreprocessorDefinitions>_AFXDLL;%(PreprocessorDefinitions)</PreprocessorDefinitions>')
    [void]$sb.AppendLine("      <AdditionalIncludeDirectories>$Includes;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>")
    [void]$sb.AppendLine('    </ResourceCompile>')
}
[void]$sb.AppendLine('  </ItemDefinitionGroup>')

$commonDefs = 'WIN32;_WINDOWS;_FANGDEF_PLATFORM_WIN;_FANGDEF_ENABLE_DEV_FEATURES;_CRT_SECURE_NO_WARNINGS;_CRT_NONSTDC_NO_DEPRECATE'
if ($Defines) { $commonDefs = "$Defines;$commonDefs" }
foreach ($cfg in 'Debug','Release') {
    $cfgDef = if ($cfg -eq 'Debug') { '_DEBUG' } else { 'NDEBUG' }
    [void]$sb.AppendLine("  <ItemDefinitionGroup Condition=`"'`$(Configuration)'=='$cfg'`">")
    [void]$sb.AppendLine('    <ClCompile>')
    if ($cfg -eq 'Debug') {
        [void]$sb.AppendLine('      <Optimization>Disabled</Optimization>')
        [void]$sb.AppendLine('      <RuntimeLibrary>MultiThreadedDebugDLL</RuntimeLibrary>')
    } else {
        [void]$sb.AppendLine('      <Optimization>MaxSpeed</Optimization>')
        [void]$sb.AppendLine('      <FunctionLevelLinking>true</FunctionLevelLinking>')
        [void]$sb.AppendLine('      <StringPooling>true</StringPooling>')
        [void]$sb.AppendLine('      <RuntimeLibrary>MultiThreadedDLL</RuntimeLibrary>')
    }
    [void]$sb.AppendLine("      <PreprocessorDefinitions>$cfgDef;$commonDefs;%(PreprocessorDefinitions)</PreprocessorDefinitions>")
    [void]$sb.AppendLine('    </ClCompile>')
    [void]$sb.AppendLine('  </ItemDefinitionGroup>')
}

[void]$sb.AppendLine('  <ItemGroup>')
Get-Content $SrcList | Where-Object { $_.Trim() } | ForEach-Object {
    $w = $_.Trim().Replace('/', '\')
    [void]$sb.AppendLine("    <ClCompile Include=`"$w`" />")
}
[void]$sb.AppendLine('  </ItemGroup>')
if ($Rc) {
    [void]$sb.AppendLine('  <ItemGroup>')
    [void]$sb.AppendLine("    <ResourceCompile Include=`"$Rc`" />")
    [void]$sb.AppendLine('  </ItemGroup>')
}
[void]$sb.AppendLine('  <Import Project="$(VCTargetsPath)\Microsoft.Cpp.targets" />')
[void]$sb.AppendLine('</Project>')

[System.IO.File]::WriteAllText($Out, $sb.ToString(), (New-Object System.Text.UTF8Encoding $false))
$count = ([regex]::Matches($sb.ToString(), 'ClCompile Include')).Count
Write-Output "wrote $Out ($count sources)"
