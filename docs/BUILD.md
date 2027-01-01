# Building maggot

The build is CMake, for Windows. It builds the game as 32-bit and as
[64-bit](#64-bit). There are two engine libraries, linked together: Fang2, the original, and
Canine, which is taking over from it module by module.

## Prerequisites

- Visual Studio 2026 with Desktop development with C++ and
  **C++ MFC for the v145 build tools (x86 & x64)** (the shell `ma_win`
  is an MFC dialog app, and two engine files include MFC headers). Without it
  the build stops at `Cannot open include file: 'afxwin.h'`.
- CMake 4.2 or newer, the first version that knows Visual Studio 2026. The copy
  that comes with Visual Studio will do.
- The source of Pawn 4.2, the script VM. The build looks for it in
  `..\dep_src\pawn-4.2.7707\`, or in the folder that you set `MAGGOT_PAWN_DIR` to.
  Don't change it: [its licence](PORT_PLAN.md#libraries) is more permissive for an unmodified copy.
- The source of OpenAL Soft 1.25.2, for sound, in `..\dep_src\openal-soft-1.25.2\`. Building
  it needs **MSVC v143 - VS 2022 C++ x64/x86 build tools** from the
  Visual Studio Installer, because [it doesn't compile with v145](../port/openal/README.md).
- The source of FFmpeg 9.1, for movies, in `..\dep_src\ffmpeg-9.1\`. Building it needs Git for Windows,
  for `sh`, and `make`, for example from `choco install make`.
- The [Vulkan SDK](https://vulkan.lunarg.com/sdk/home), for the Vulkan renderer, with its **Volk** and **Vulkan Memory
  Allocator** headers. The installer lists both. The build finds it through `VULKAN_SDK`, which the installer
  sets. It is tested with 1.4.370. The build only uses headers and the shader compiler `glslc`, so 32-bit needs
  nothing more. In 64-bit Debug, the game also uses its validation layer, which logs mistakes in the renderer.
- Windows 10/11 SDK (d3d9 and dinput headers ship with it).
- **No legacy DirectX SDK.** The DX8 API is mapped onto DX9 by
  `port\dx9shim\`, which also reimplements the small D3DX subset used.
- Perl (Git for Windows' bundled perl is enough) for the retail-data tools in
  `port\`. The build itself does not use it.

## Folder layout

Output goes to a `build` folder **beside** the repository, and the game looks
for its data in an `assets` folder there too. The repository folder can have
any name:

```
<parent>\
  maggot\    <- this repository
  assets\    <- mettlearms_xb.mst and the rest of the Xbox files
  dep_src\   <- source of other projects: pawn-4.2.7707\, openal-soft-1.25.2\, ffmpeg-9.1\
  shared_libs\  <- libraries built from them, in x86\ and x64\
  build\     <- created by the build
```

The files in `assets\` come from your own copy of the Xbox disc. A disc image
has to be unpacked first, for example with extract-xiso.

## Steps

Run these from the repository root. Any terminal with `cmake` on the path will
do.

1. Build OpenAL Soft and FFmpeg (once; takes two or three minutes for OpenAL Soft and about five for
   FFmpeg). This installs them for 32-bit and 64-bit in `..\shared_libs\`:

   ```powershell
   cmake -P port/openal/build.cmake
   ```

   ```powershell
   cmake -P port/ffmpeg/build.cmake
   ```

   CMake finds them there as the packages `OpenAL` and `FFmpeg`. To use other builds of them, set
   `CMAKE_PREFIX_PATH`, which is searched first. FFmpeg has to have its Bink decoder enabled. CMake
   checks that, and stops if it isn't there.

2. Configure (once; later builds redo it by themselves when needed):

   ```powershell
   cmake --preset win32
   ```

   This also writes a solution, `..\build\maggot.slnx`, for working in Visual
   Studio. Don't edit it or its projects: change the `CMakeLists.txt` files.

3. Build (Release to play, Debug to diagnose - FASSERTs and /RTC1 are Debug-only):

   ```powershell
   cmake --build --preset release
   ```

   ```powershell
   cmake --build --preset debug
   ```

   `ma_win.exe`, `ma_win_dx9.exe` and their `.pdb` files land in `..\build\<Configuration>\`, everything
   else elsewhere in `..\build\`. The build also copies
   `soft_oal.dll` (OpenAL Soft, sound output) and `data\quitword.tga` (the menu's Quit row)
   beside the exe. Without `soft_oal.dll` the game still runs, but
   without sound. FFmpeg, which plays the movies, is [not copied](#ffmpeg).

   <a id="renderer"></a>There are two programs because there are two renderers. `ma_win_dx9.exe` has Direct3D 9, and
   `ma_win.exe` has Vulkan, which [only draws shapes and text yet](STATUS.md#step-5e-3). Start either one: if the
   other one has the renderer to use, it [starts that](STATUS.md#step-5d-4). That is Direct3D 9, unless
   `ma_win.ini` says something else:

   ```ini
   [VIDEO]
   RENDERER=vulkan
   ```

   `dx9` or `vulkan` on the command line goes before the setting.

   Expect about 3,000 warnings from a full build, nearly all C4091 from the
   2003 headers.

   Shaders are part of the build. It compiles `port\shasm\shasm.cpp` (a
   ps.1.1/vs.1.1 assembler replacing NVIDIA's nvasm), then assembles 123 shaders
   from `Lib\Fang2\dx\` into `..\build\Lib\Fang2\shaders\`: 122
   `CompiledPShader*/VShader*` headers plus `win\fdxsh_psprite.cvs`. An edited
   shader is assembled again by the next build.

   So are the scripts. `port\scriptconv\` converts the 200 in the master file to
   [Pawn's format](STATUS.md#step-3a), in `data\scripts\` beside the exe, where the
   game reads them. They are retail data, so don't hand them out with a build.
   CMake looks for the master file in `..\assets\`, or in the folder that you set
   `MAGGOT_ASSETS_DIR` to. Without one, it warns and leaves the scripts out, and levels
   then run without them. Once the file is there, run the `cmake --preset` command again.

4. After editing a shader, also run it past the real Direct3D 9 runtime - the
   game creates shaders at startup and a rejected one fails silently:

   ```powershell
   cmake --build --preset validate-shaders
   ```

   It should report `0/123 shaders failed validation`; a failing vertex shader
   is narrowed to its first rejected instruction.

5. <a id="ffmpeg"></a>Put FFmpeg on the `PATH`. The game doesn't come with it, and expects it to be
   installed on the computer: `avcodec-63.dll`, `avformat-63.dll` and `avutil-61.dll`, which are
   FFmpeg 9.x, with the Bink decoder enabled and of the same width as the game. Without them, the game
   says what is missing when it starts, and runs without movies. To use the ones from step 1 in
   the current terminal, for the 32-bit game:

   ```powershell
   $env:PATH = "$(Resolve-Path ..\shared_libs\x86\bin);$env:PATH"
   ```

   For the 64-bit game, use `x64` instead of `x86`. Visual Studio does this by itself when it
   starts the game.

6. Runtime: `ma_win.exe` finds `..\..\assets\mettlearms_xb.mst` by itself.
   Loose `.wvs` streams and movies are read from the master file's directory.
   `ma_win.ini` sits beside the exe; the log is teed to `ma_win.log` (previous
   run kept as `ma_win.prev.log`); crash and hang reports go to `crash.log` /
   `hang.log`; F12 saves JPEG screenshots to `screenshots\`.

<a id="64-bit"></a>

## The 64-bit build

It runs the game, but has been played much less than the 32-bit build.
[`STATUS.md`](STATUS.md#step-2b-8) has what was checked. It goes in its own folder, so it
doesn't touch the 32-bit one:

```powershell
cmake --preset x64
```

```powershell
cmake --build --preset x64-release
```

```powershell
cmake --build --preset x64-debug
```

Output lands in `..\build-x64\<Configuration>\`. `soft_oal.dll` is copied beside the exe.
The movies need the 64-bit [FFmpeg](#ffmpeg) on the `PATH`.

Expect about 3,000 warnings here too. C4302, C4311 and C4312 are errors: they mark a
place that cuts a pointer to 32 bits. If a script needs the object,
[give it a handle](STATUS.md#step-3c).

<a id="comparing-pictures"></a>

## Comparing pictures

To see whether a change to the renderer changes what it draws, save pictures before and after, and compare them.
[`STATUS.md`](STATUS.md#step-5a) has the background. The two tools aren't part of a normal build:

```powershell
cmake --build --preset x64-release --target rendertest picdiff
```

They land beside the exe, in `..\build-x64\Release\`, and the commands below are run from there.
A program makes the folder it saves to, but not the ones above it, so `C:\pictures` has to exist here.

**Test scenes.** Draws each one in a window, and saves it in the folder. `scene=NAME` draws only one.
`anisotropy=16` turns on anisotropic filtering.

```powershell
.\rendertest.exe C:\pictures\scenes1
```

`rendertest_vk.exe`, a target of its own, does the same with the Vulkan renderer. It can't draw everything yet.
[STATUS.md](STATUS.md#step-5e-3) says which scenes have to match.

**The game.** Plays a level without sound and without anyone at the controls, saves pictures, and quits. Mines 1
takes about 10 seconds.

```powershell
.\ma_win.exe pictures world=wedmmines01 folder=C:\pictures\mines1 frames=60,300,600
```

- `world=` is the level's world file, and `folder=` is where the pictures go.
- `frames=` counts from the level's start, 60 for each second.
- `dx9` or `vulkan` picks [the renderer](#renderer).
- `camera=X,Y,Z,YAW,PITCH` keeps the camera in one place. `pictures.txt` in the folder has the camera of each
  picture in this form.
- The size and the other video settings come from `ma_win.ini`, so they have to be the same for both runs.
- Compare Release with Release. Debug [lights some things differently](STATUS.md#step-5a).

**Comparing.** Prints how much each picture differs. In the third folder, it puts a PNG for each one that does,
with both pictures and their difference side by side.

```powershell
.\picdiff.exe C:\pictures\mines1 C:\pictures\mines2 C:\pictures\difference
```

`limit=N` ignores differences of up to N out of 255, and `share=N` allows N percent of the pixels to differ. All
three programs return 0 if all is well, so a script can use them.

## Project structure

- `CMakeLists.txt` - compiler settings shared by the engine and the game, with
  the reason for each
- `Lib\Canine\`, `Lib\Fang2\`, `App\ma\`, `port\pawn\`, `port\shasm\`,
  `port\scriptconv\`, `port\picdiff\`, `port\rendertest\` - one `CMakeLists.txt` each. To add or remove a source
  file, edit the list in the one it belongs to.
  Windows-only sources are in a list of their own. The renderers are two libraries: `render_dx9`, in
  `Lib\Fang2\CMakeLists.txt`, and `render_vk`, in `Lib\Canine\CMakeLists.txt`
- `CMakePresets.json` - the commands above
- `port\dx9shim\` - DX8-on-DX9 compatibility layer, until [step 5](PORT_PLAN.md#step-5)
- `port\shasm\` - shader assembler (`shvalid` checks all 123 shaders)
- `port\scriptconv\` - script converter
- `port\rendertest\` and `port\picdiff\` - test scenes, and [comparing pictures](#comparing-pictures)
- `port\pawn\` - builds Pawn from `dep_src`
- `port\crashlog\` - crash/hang capture
- `port\menuart\` - the menu's "Quit Game" art and the script that builds it
- `port\xbevocab\` - retail-data tools (see [`retail-data-audit.md`](retail-data-audit.md))
- `port\audio\` - `xbadpcm2wav.pl`, retail audio to .wav
- `port\openal\` - builds OpenAL Soft from `dep_src` (see its README)
- `port\ffmpeg\` - builds FFmpeg from `dep_src` (see its README)
- `port\stb\` - stb_image_write 1.19, which saves the screenshots, and its licence. Unmodified
- `cmake\` - tells CMake how to find FFmpeg
- `make_ma.bat` and the `.dsp`/`.vcproj` files under `App\` and `Lib\` are the
  studio's originals and are not used
