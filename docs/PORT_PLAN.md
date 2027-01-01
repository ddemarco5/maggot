# maggot plan

What this fork is for, the steps in order, and what is known to be in the way.
[`STATUS.md`](STATUS.md) says where things actually stand.

This replaces metal-arms-pc's plan. Its Direct3D 9 renderer roadmap (shadow
rework, normal mapping, POM, SMAA) is not carried over; the original is in
this file's history at the fork point, commit `ae8acae`.

## Goals

1. **Divest from the legacy backend.** Stop depending on the 2003-era DirectX
   stack the engine was written for.
2. **CMake, set up for cross-platform builds.** One build description,
   replacing the generated Visual Studio projects.
3. **No 32-bit dependency.** The game compiles and runs as a 64-bit program.
4. **An engine of our own.** Parts of Fang2 that need more than a simple change
   are rewritten in [Canine](#canine), which gradually takes over from it.

Later, once the port is far enough along: the [Canine pivot](#canine-pivot) to
modern interfaces, and [C++23](#later-c23) for the code Canine has not replaced.

## What changes from metal-arms-pc

| | metal-arms-pc | maggot |
|---|---|---|
| Aim | Faithful "hypothetical 2003 PC port" | Modern, portable codebase |
| Engine | Fang2, patched in place | Fang2, replaced module by module by Canine |
| Build | Generated VS2022 projects | CMake, with VS2026 |
| Architecture | 32-bit only | 64-bit |
| Graphics | DX8 calls mapped onto Direct3D 9 | A Vulkan renderer of its own |
| Movies | Bink, 32-bit only | FFmpeg |
| 64-bit and Vulkan | Left to a later, separate project | Two of the first five steps |

What carries over: retail Xbox data is still ground truth, game logic still
runs on the fixed 60 Hz tick, and the port's fixes all stay. None of the five
steps below is meant to change how the game looks or plays, so the inherited
32-bit Direct3D 9 build is the reference to compare against. For drawing, the original Direct3D 8 code
[goes before it](#step-5-truth).

<a id="canine"></a>

## Canine

Canine is maggot's own engine. It lives in `Lib/Canine/`, next to
`Lib/Fang2/`, and grows by taking over Fang2 one module at a time. The game
links both: Canine for what has been replaced, Fang2 for everything else.

It goes through two stages:

1. **Drop-in (now).** Canine modules keep Fang2's names, types and headers, so
   the game and the rest of Fang2 don't notice the swap.
2. **The [Canine pivot](#canine-pivot) (later).** Interfaces are modernised,
   callers are updated, and the old Fang2 code is cleaned out.

### When code moves to Canine

| Situation | What to do |
|---|---|
| A simple, local change fixes it: a cast to `uintptr_t`, a pointer difference, a compiler intrinsic for one instruction | Fix it in place in Fang2 |
| It cannot become 64-bit with a simple change: the data layout or the design depends on 4-byte pointers, or the code is mostly inline assembly | Rewrite the module in Canine |
| It works, but a modern machine could do it much better | Candidate for Canine, as a change of its own and not mixed into a fix |
| It is the script VM | [Pawn](#pawn), with what it needs around it in Canine |
| It is game code in `App/ma` | Never Canine. Edit it where it is; it can call Canine |

**Canine is an engine, not a home for game code.** Bots, weapons, missions, menus
and the script functions that belong to the game stay in `App/ma`, even when
they are rewritten.

### Rules for a swap

- **A whole module at a time**: its header, `.inl` and sources, including the
  `dx/fdx8*` half where there is one. Replacing single functions would leave
  the same symbols defined in both libraries.
- **One owner per module.** The old sources come out of the Fang2 build in the
  same change that adds the Canine ones.
- **Old files stay, marked and unbuilt.** Each gets a deprecation comment at the
  top saying which Canine file replaced it. They go in the pivot.
- **The old header must forward to the new one.** Fang2 includes its headers by
  bare name (`#include "fres.h"`), and the compiler looks in the including
  file's own folder first. A left-over `Lib/Fang2/fres.h` would therefore win
  inside Fang2 while other code got Canine's, and the two could disagree on a
  type's layout without any error. So the old header keeps its text disabled
  and only includes the Canine one:

  ```cpp
  // DEPRECATED: replaced by Lib/Canine/fres.h. Not built; kept for reference
  // until the Canine pivot.
  #include "../Canine/fres.h"
  #if 0
  // ...original contents...
  #endif
  ```

- **No Fang2 code in Canine.** Fang2 is proprietary and Canine should be free to
  distribute, so nothing is copied across: no functions, tables, macros or
  comments. The same goes for sample code whose licence isn't known to allow it.
  Use a compiler intrinsic or the standard library where one gives the right
  results, checked against the old code, and write the rest from scratch. Until
  the pivot a drop-in still has to share names, parameters and type layouts.
- **Same observable behaviour.** Same results, same retail data, same
  `ModuleStartup`/`ModuleShutdown` pair, since the startup table in
  `Lib/Fang2/fmodules.cpp` calls them by name and in order.
- **C++23 inside, C++14 at the edge.** Canine's `.cpp` files are written in
  C++23. Headers that Fang2 or the game include stay valid C++14, because that
  code still builds as C++14.
- **The same build settings as Fang2** where they affect shared types: the
  `_FANGDEF_*` defines and `/Zc:wchar_t-`.
- **No new Windows or DirectX dependencies** outside files that are clearly
  platform-specific.

The two libraries will call into each other: a Canine module still uses Fang2
modules that have not moved, and Fang2 uses Canine's. The build has to allow
that circular link.

### First candidates

From reading the source, not from a build, so treat it as a starting list. The
easy ones to begin with are described in
[`Lib/Canine/FIRST.md`](../Lib/Canine/FIRST.md).

| Module | Files | Why | Where |
|---|---|---|---|
| Maths | `fmath*`, `dx/fdx8math*`, `dx/fdx8gcmath_*`, `fsintbl` | Held most of the engine's inline assembly | Canine. **Done**, see [STATUS.md](STATUS.md#canine-maths) |
| Script VM | SmallAMX, `FScript*` | Keeps pointers in 32-bit cells, and the VM dated from 2002 | Canine. **Done**: [current Pawn](#pawn), a converter for retail's scripts, and the handle table |
| Data loaders | `dx/fdx8load`, `Fworld`, `fvis`, `fshaders`, `fanim`, `fcamanim`, `fgamedata`, `fsndfx`, `ftext` (fonts) | Use the file as the live struct, with 4-byte pointers inside | Canine: read the disc layout, build separate native structs |
| CPU detection | `fcpu.h`, `dx/fdx8cpu.cpp` | Was inline assembly that still tested for an 8086, 286 and 386 | Canine. **Done**, see [STATUS.md](STATUS.md#step-2a) |
| Timer | `ftimer.h`, `dx/fdx8timer.cpp` | Tied to Windows. Its assembly is gone | Canine, early |
| Aligned pool, random numbers, system info | `falignedpool`, `fmath_rand`, `fsysinfo` | Small and easy to check | Canine, early |
| Movies | `fmovie2.h`, `dx/fdx8movie2.cpp` | Bink is 32-bit only | [Done](STATUS.md#step-4c): Canine, using [FFmpeg](#ffmpeg) |
| Renderer | `dx/fdx8sh`, `dx/fdx8tex`, `dx/fdx8vid`, `dx/fdx8mesh`, `dx/fdx8draw` and others | Written against DirectX 8 | Canine, in [step 5](#step-5) |
| Sound | `faudio`, `dx/fdx8audio.cpp`, `dx/fdx8openal.cpp` | Tied to Windows, and nearly 5,000 lines | Canine. See [OpenAL Soft](#openal) |
| Heaps and pools | `fheap`, `fres`, `fdatapool`, `dx/fDX8AMem` | Addresses kept or compared as `u32` | Decide when there; much of it looks simple |
| Collision | `fcoll_*`, `fmesh_coll`, `dx/fdx8mesh_coll` | Pointer arithmetic through `u32`; reads packed retail data | Decide when there |
| Linked lists | `flinklist` | Pointer plus a byte offset, cast through `s32` | Simple fix in Fang2 |

<a id="libraries"></a>

## Third-party libraries

Checked on 2026-12-31. OpenAL Soft and FFmpeg sit behind Canine modules, so the
game never calls them directly.

<a id="openal"></a>

### Sound: OpenAL Soft

[OpenAL Soft](https://github.com/kcat/openal-soft/releases/tag/1.25.2) 1.25.2 is the latest
stable release. We build it ourselves, in 32-bit and 64-bit. [Its README](../port/openal/README.md)
has the details. All sound goes through it, and without it the game runs silent.

- **Later:** move the sound module to Canine. `dx/fdx8audio.cpp` is still nearly 5,000 lines.

Keep it as a separate DLL, which also suits its LGPL licence. Update it with normal releases
rather than its rolling pre-releases.

<a id="ffmpeg"></a>

### Movies: FFmpeg (libavcodec)

**libavcodec can decode this game's movies.** All 39 movies on the retail disc
are Bink 1 files, version `BIKi`. FFmpeg's
[video decoder](https://github.com/FFmpeg/FFmpeg/blob/master/libavcodec/bink.c)
has code for that version, and it decodes the sound format they use.

| | On the disc | In FFmpeg |
|---|---|---|
| Video | `BIKi`, mostly 640x480 at 29.97 fps | Supported; outputs YUV 4:2:0, limited range |
| Sound | 36 with one stereo Bink DCT track at 22.05 or 44.1 kHz, 3 silent | Supported (`binkaudio_dct`) |
| Language tracks | Every track has ID 0, the engine's value for English | Track ID is exposed as the stream ID |
| Looping (loading screen) | Needed | The Bink reader can seek back to the first frame |
| Bink 2 | Not used | Not supported, so it doesn't matter |

All 39 have been decoded, and the result is [the same as Bink's](STATUS.md#step-4b), apart from a few
single pixels and the loudest peaks in the sound.

How Canine uses it, [since 4c](STATUS.md#step-4c):

- **FFmpeg only decodes.** libavformat reads the `.bik` container and libavcodec decodes it. Canine
  converts the picture to RGB and the sound to 16 bits itself, so libswscale and libswresample
  aren't needed.
- **Our own timing.** Canine decides when the next frame is due and skips late ones, with the
  position of the sound as the clock.
- **Sound through OpenAL**, with Bink's volume curve.
- **The player's own FFmpeg.** The game doesn't come with FFmpeg's DLLs. It expects them to be installed,
  checks for them and the Bink decoder when it starts, and says so if they are missing.

Which build we compile with:

- **Version:** 9.1, the latest stable release (2026-11-20). The source is in
  `dep_src/ffmpeg-9.1`.
- **Our own build, with just the Bink parts.** [Its README](../port/ffmpeg/README.md) says how it is
  made and how the game's build finds it.
- **Licence:** FFmpeg is LGPL 2.1 or later by default. Keep it that way: build
  without `--enable-gpl` and `--enable-nonfree`, and link to it as DLLs. If a build is ever handed
  out with them, follow the [project's checklist](https://ffmpeg.org/legal.html).

### Scripts: Pawn

Pawn 4.2.7707 (October 2026) is the latest release. Development has moved to
[Codeberg](https://codeberg.org/compuphase/pawn); the GitHub repository is
archived. The source is in `dep_src/pawn-4.2.7707` and is built into the game, so it needs no DLL.

- **It has to stay unmodified.** The licence is Apache 2.0, with an exception that allows
  static linking, and the exception only covers an unmodified copy.
- **It only loads compiled scripts of version 11.** Retail's are version 5, so they are
  converted, for now during the build and [later at first run](#first-run).
- **New scripts written for Pawn 4** need more work. Its compiler passes natives an
  address where retail's scripts pass an offset into script data, so natives would
  have to accept both.

### Vulkan: volk and Vulkan Memory Allocator

Both come with the Vulkan SDK as source, and are built into the game. Both are under the MIT licence.
[volk](https://github.com/zeux/volk) loads Vulkan when the game starts, so the game can say so if it isn't there.
[Vulkan Memory Allocator](https://gpuopen.com/vulkan-memory-allocator/) divides the graphics card's memory.

### Screenshots: stb_image_write

[stb_image_write](https://github.com/nothings/stb) 1.19 writes the screenshots. It is a single header, in the public
domain or under the MIT licence, and is built into the game. Unlike the other libraries, it is in this repository, in `port/stb`.
It [replaced Intel JPEG](STATUS.md#screenshots).

## Step 1: compile with CMake

**Done** (2026-12-31). See [STATUS.md](STATUS.md#step-1-cmake).

## Step 2: compile as 64-bit

**Done** (2026-12-31). See STATUS.md:

- **2a, it compiles and links:** [what changed](STATUS.md#step-2a)
- **2b, it runs**, in eight pieces:
  - 1: [textures and fonts](STATUS.md#step-2b-1)
  - 2: [game data tables](STATUS.md#step-2b-2)
  - 3a: [meshes and collision](STATUS.md#step-2b-3a)
  - 3b: [shader registers](STATUS.md#step-2b-3b)
  - 4: [animations](STATUS.md#step-2b-4)
  - 5: [levels](STATUS.md#step-2b-5)
  - 6: [sounds and particles](STATUS.md#step-2b-6)
  - 7: [AI path data](STATUS.md#step-2b-7)
  - 8: [cut pointers](STATUS.md#step-2b-8)

<a id="pawn"></a>

## Step 3: move the script VM to Pawn

**Done** (2026-12-31). See STATUS.md:

- 3a: [scripts converted during the build](STATUS.md#step-3a)
- 3b: [scripts running on Pawn](STATUS.md#step-3b)
- 3c: [handles instead of pointers](STATUS.md#step-3c)
- 3d: [no more 2 GB limit](STATUS.md#step-3d)

<a id="step-4"></a>

## Step 4: our own OpenAL and FFmpeg libraries

**Done** (2026-12-31). See STATUS.md:

- 4a: [OpenAL Soft in both builds](STATUS.md#step-4a)
- 4b: [our own FFmpeg](STATUS.md#step-4b)
- 4c: [movies played by FFmpeg](STATUS.md#step-4c)
- 4d: [no more DirectSound](STATUS.md#step-4d)

<a id="step-5"></a>

## Step 5: a Vulkan renderer

**In progress:** 5a to 5e are done. The rendering backend is rewritten for Vulkan, in `Lib/Canine/vk/`, under
the [rules for a swap](#canine). It takes 17 pieces. Until the last one, the Direct3D 9 renderer stays
available, so that every piece can be compared with it.

**There is no shim.** An earlier version of this plan put a DX8 to Vulkan translation layer, such as
DXVK, under the old code. Vulkan is the goal, so that would be work to throw away later.

- [Where we start](#step-5-start)
- [Decisions](#step-5-decisions)
- [From fixed function to Vulkan](#step-5-mapping)
- [How a piece is tested](#step-5-testing)
- [The pieces](#step-5-pieces)
- [Risks](#step-5-risks)
- [Sources](#step-5-sources)

<a id="step-5-start"></a>

### Where we start

The engine is written against the DirectX 8 API. `port/dx9shim/` maps that onto Direct3D 9. Nearly all
of it is in `Lib/Fang2/dx/`: about 26,000 lines in a dozen files.

| Old file | Lines | What it does |
|---|---|---|
| `fdx8sh.cpp` | 7,045 | Materials, lights, fog pass, reflections, liquids |
| `fdx8tex.cpp` | 5,368 | Textures and render targets |
| `fdx8vid.cpp` | 1,716 | The device. It had 3,317 lines before the window left in [5c](#step-5c) |
| `fdx8mesh.cpp`, `fdx8vb.cpp` | 3,020 | Meshes and vertex buffers |
| `fdx8draw.cpp`, `fdx8text.cpp` | 2,499 | Simple shapes and text, without shaders |
| `fdx8shadow.cpp` | 1,542 | Shadows |
| `fdx8psprite.cpp` | 1,209 | Point sprites |
| `fdx8viewport.cpp`, `fdx8xfm.cpp` | 1,471 | Viewports and matrices |

**What helps:**

- **The interface is already neutral.** The game calls `fdraw_*`, `fsh_*`, `ftex_*`, `fvid_*`,
  `fviewport_*`, `fshadow_*`, `fpsprite_*` and a few class methods. About 118 of the backend's 272 public
  functions are used from outside it (matched by name, so roughly).
- **Little Direct3D leaks out.** No code outside the backend touches a Direct3D buffer, except the mesh
  loader, which sets up the structs. What's left is a handful of includes, names and calls.
- **Retail needs less than the engine offers.** Its 28,359 materials use:

| | Used by retail |
|---|---|
| Surface shaders | 38 of 66. 16 of those are in 31 materials or fewer |
| Light shaders | 5 |
| Specular shaders | 3, in 163 materials |
| Vertex formats | 3: one or two sets of texture coordinates, or bone weights |
| Vertex buffers with tangents, for bump maps | 1,637 |
| Texture formats on the disc | DXT3 (3,833), DXT1 (133), and 43 uncompressed |

These are counts of what the files contain, not of what is on screen. The game also picks some shaders
itself, such as the one for moving reflections.

**What makes it involved:**

- **Shaders.** The 123 shaders are ps.1.1/vs.1.1 assembly. Vulkan needs SPIR-V.
- **Fixed-function drawing.** Shapes, text, sprites, the fog pass, movies and part of the liquids are drawn
  without shaders. Vulkan has no such mode.
- **Many passes.** A mesh is drawn once for its base, then again for more lights, lightmaps, shadows, its
  surface and its shine. The later passes only draw where the depth is exactly **equal**.
- **What the driver does now.** Memory, uploads, synchronisation and the swap chain become our job.
- **The inherited extras.** MSAA, render scale and sharper shadows were added for Direct3D 9.

`Lib/Fang2/gc/`, the GameCube version, shows what a backend without DirectX has to provide.

<a id="step-5-decisions"></a>

### Decisions

**Agreed** (2026-12-31).

| | Decision | Why, and what else was considered |
|---|---|---|
| **1. The switch** | **Two programs from one build:** `ma_win.exe` and `ma_win_dx9.exe`. `RENDERER` under `[VIDEO]` in `ma_win.ini`, or `dx9` or `vulkan` on the command line, picks one. If the wrong one is started, it starts the other and ends | Both renderers define the same functions and classes, so they can't be linked into one program as they are. One program would need a table of some 118 functions, plus the class methods, that gets thrown away at the end |
| **2. Vulkan version** | **1.3** | It has dynamic rendering, simpler synchronisation and most dynamic state built in, so there is much less to write. AMD's and NVIDIA's cards since about 2017 have it. 1.4 would only save a little more |
| **3. Shaders** | **New ones in GLSL**, compiled to SPIR-V by the build | Canine can't contain Fang2's shaders, and a mechanical translation would still be Fang2's. The old ones are mostly variations on a theme, so far fewer are needed |
| **4. Libraries** | The Vulkan SDK to build, with **volk** (loads Vulkan) and **Vulkan Memory Allocator**. Both are MIT | Nothing extra ships with the game: `vulkan-1.dll` comes with the graphics driver. volk needs no import library, which matters because the SDK here has none for 32-bit |
| **5. Passes** | **Keep the original ones** | Merging them would be faster, but then no pass could be compared with the old one. It can be done afterwards |

**Why GLSL and not HLSL:** the equal-depth passes need positions marked `invariant`. Tried with SDK 1.4.370:
`glslc` writes that mark into the SPIR-V. `dxc`, given HLSL's `precise`, writes a weaker one.

Decision 3 also means that no shaders have to be made at [first run](#first-run): they are our own and can
be handed out compiled.

**The one-owner rule while there are two renderers:** each *program* has one owner per module. Old files
stay in the build, in a library of their own, and get their deprecation comment in 5q. The interface headers
(`fdraw.h`, `fsh.h` and so on) belong to the engine's core and stay as they are until the
[pivot](#canine-pivot).

<a id="step-5-mapping"></a>

### From fixed function to Vulkan

| Direct3D 8 | Vulkan |
|---|---|
| Render states, one at a time | The backend collects them. At a draw, those that Vulkan 1.3 can change at any time (depth test and write, culling, stencil, viewport) are set as **dynamic state**. The others (blending, colour mask, shaders, vertex format) pick a pipeline |
| No pipelines | Made when first needed and kept by key. A pipeline cache on disk, plus a list of the ones seen before, makes them during loading. 5p checks for stutter |
| Texture stages and colour functions of `fdraw` | One shader, whose variants come from **specialization constants**. Only for things with a few possible values, never for colours or sizes |
| Alpha test | `discard` in the shader. Variants without it keep the early depth test |
| Generated texture coordinates, texture matrices | In the shader. For `fdraw`, the processor calculates the texture coordinates, because it copies those vertices anyway |
| Direct3D's own fog | Not needed. The original never turns it on. All fog is the fog pass ([5j](#step-5j)) |
| Shader constants | One large buffer per frame, and an offset for each draw. Small numbers, such as texture indices, go in push constants |
| `SetTexture` | All textures are in one big table, and a draw gives their index |
| Locking a dynamic vertex buffer | The same kind of per-frame buffer |
| ps.1.1's limited number range | Explicit clamps, wherever the old result depends on them. Colours that go into a pixel shader are limited to 0 to 1, and constants to -1 to 1 |
| Depth bias | Added to the position in the vertex shader, with the same value as in Direct3D 9. Vulkan's own bias has another unit |
| Pixel centres half a pixel off, and y pointing down in Vulkan | Both handled **in one place**, where the viewport is set: moved by half a pixel and with a negative height |
| `EQUAL` depth between passes | One shared function for the position in all mesh shaders, and `invariant gl_Position` |
| Render targets and `StretchRect` | Dynamic rendering, with MSAA resolved at the end, and a full-screen pass to scale |
| Lost devices | Gone. Only the swap chain is made again, when the window changes |
| Gamma ramp | Part of the last full-screen pass, so brightness also works in a window |

**Colour stays as it is:** 8 bits per channel, no sRGB conversion. The passes add up differently otherwise.

<a id="step-5-testing"></a>

### How a piece is tested

5a makes three tools, before any Vulkan code:

1. **Test scenes** (`port/rendertest`): a small program that draws fixed scenes through the engine's own
   functions and saves a picture of each. It is built once for each renderer, from the same source. Every
   piece adds its scenes. Those with retail meshes are skipped without the retail data.
2. **A picture run of the game**: starts a level with a fixed time step and random seed, and the camera in
   a given place. It saves pictures at given frames, without compression losses, and quits.
3. **A compare tool** (`port/picdiff`): takes two folders of pictures. It reports the largest and the average
   difference and how many pixels differ, and saves a picture of the differences.

**Direct3D 9 is compared with itself first.** What differs between two runs of it is noise, and the limit for
Vulkan is set from that. Filtering and edges can differ by a little between the two APIs, so identical
pictures aren't the goal. Every difference above the limit gets an explanation or a fix.

<a id="step-5-truth"></a>**What the original Direct3D 8 code does is the truth, not our Direct3D 9 renderer.** That one is good for
comparing pictures, but the port from Direct3D 8 to 9 may well have mistakes. [Depth bias](STATUS.md#depth-bias) was one.
So for each piece:

- Read the original code too. It is in the first commit, for example
  `git show 1cb5dcd:Lib/Fang2/dx/fdx8draw.cpp`. What was changed since is mostly in `port/dx9shim/`.
- If Direct3D 9 is wrong, fix it there as well, even though it goes in the end. Then the pictures can be compared, and
  nothing is missing in Vulkan because it was missing in Direct3D 9.
- Never copy a mistake into Vulkan to make the pictures match.

Each Vulkan piece (5d to 5q) is finished when:

- its scenes and its level match the Direct3D 9 pictures
- the validation layers, including those for synchronisation, report nothing in the 64-bit Debug build
- the 32-bit and 64-bit builds both compile, and `ma_win_dx9.exe` still gives the same pictures as before, apart
  from [mistakes that were fixed](#step-5-truth)
- STATUS.md says what was checked

As before, one level is compared per piece. All levels come in 5p.

**Whatever isn't ported yet draws nothing**, and logs its name once. So the Vulkan program links and runs
from 5d on, and the log shows what's missing.

<a id="step-5-pieces"></a>

### The pieces

Size is a guess at the new code: **S** is under 500 lines, **M** up to 1,500, **L** more.

| | Piece | Size | What you can see when it's done |
|---|---|---|---|
| | **Preparation, on Direct3D 9** | | |
| 5a | [Pictures to compare](#step-5a) | M | The old renderer compared with itself |
| 5b | [Direct3D out of the shared code](#step-5b) | M | The same game |
| 5c | [The window](#step-5c) | M | The same game |
| | **Vulkan on the screen** | | |
| 5d | [Device, frame and switch](#step-5d) | L | A cleared window, and the switch |
| 5e | [Textures, shapes and text](#step-5e) | L | Text and HUD shapes |
| 5f | [Movies](#step-5f) | S | The intro movies |
| | **Levels** | | |
| 5g | [Plain meshes](#step-5g) | L | The menus. Levels and bots with vertex lighting |
| 5h | [Materials](#step-5h) | L | Layers, details, glass and shine |
| 5i | [Lightmaps](#step-5i) | M | The levels' real lighting |
| 5j | [Fog and render targets](#step-5j) | M | Fog, and the TV screens in the coliseum |
| | **Effects** | | |
| 5k | [Shadows](#step-5k) | M | Shadows |
| 5l | [Lights per pixel and bump maps](#step-5l) | M | Spotlights and bumps |
| 5m | [Point sprites](#step-5m) | S | Smoke, sparks and explosions |
| 5n | [Liquids and reflections](#step-5n) | L | Water, molten metal and mirrors |
| | **Finishing** | | |
| 5o | [Picture settings](#step-5o) | M | MSAA, render scale, brightness |
| 5p | [Every level, and speed](#step-5p) | M | Vulkan becomes the default |
| 5q | [Direct3D goes](#step-5q) | S | One program again |

They are in order, with some room: 5f can come any time after 5e, and 5k to 5n in any order after 5j.

<a id="step-5a"></a>

**5a: pictures to compare. Done** (2026-12-31), see [STATUS.md](STATUS.md#step-5a). Two runs of Direct3D 9 are
identical, so there is no noise, and every difference that Vulkan shows is a real one. Compare Release builds:
Debug lights two things in mines 1 differently, and the cause isn't known yet.

The three tools [above](#step-5-testing), with the Direct3D 9 renderer only. The
launcher seeds the random numbers from the clock, and there is a fixed time step in the engine that the picture
run can use.
*Test:* two runs of the scenes and of mines 1 give the same pictures. If mines 1 doesn't, find out why, or limit
the run to frames that do. Change one blend mode on purpose, and the compare tool must report it.

<a id="step-5b"></a>

**5b: Direct3D out of the shared code. Done** (2026-12-31). Everything that both programs share has
to compile without a Direct3D header. Three parts, which can be reviewed on their own:

- *The structs of meshes and vertex buffers.* **Done** (2026-12-31), see [STATUS.md](STATUS.md#step-5b-1). They have
  a neutral header in Canine, `mesh/fmeshbuffers.h`, with an opaque pointer to `FRenderMesh`, which each renderer
  defines for itself. Textures already worked like that: only the renderer knows what is in `FTexData_t`.
- *Names and calls.* **Done** (2026-12-31), see [STATUS.md](STATUS.md#step-5b-2). What the shared code calls in a
  renderer, and had no header for, is in `render/frenderback.h` in Canine. The game asks `window/fwindow.h` for the
  window handle and the focus.
- *The build.* **Done** (2026-12-31), see [STATUS.md](STATUS.md#step-5b-3). The old renderer, `fmoviedraw_dx9.cpp`
  and `dx9shim.cpp` are a library of their own, `render_dx9`. The list of modules to start moved from `fdx8.cpp` to
  `fmodules.cpp`, which is shared. Each renderer starts its own modules.

*Test:* the pictures of 5a don't change, in both builds. The compiler's records (`*CL.read.1.tlog`, in the
build folder) show no `d3d9.h` outside that library. A search in the sources isn't enough, because one header
can bring in another.

<a id="step-5c"></a>

**5c: the window.** **Done** (2026-12-31), see [STATUS.md](STATUS.md#step-5c). The window, mouse, focus and list of
display modes leave `fdx8vid.cpp` for `Lib/Canine/window/`, in files for Windows only. Both renderers use it. The game
asks it for the window handle and the focus, instead of `fdx8vid_*`.
*Test:* windowed, borderless and full screen; switching away and back; the mouse in menus and in play; sound
and controllers, which need the window handle.

<a id="step-5d"></a>

**5d: device, frame and switch.** A library beside `render_dx9`, in `Lib/Canine/vk/`: start Vulkan and pick a GPU, memory, the swap chain, two
frames in flight, the per-frame buffers, uploads, clearing, and reading the picture back for screenshots. All
other functions of the interface draw nothing. Then the second program and the switch. A PC without Vulkan 1.3
gets a clear message that names the setting.
Four parts, which can be reviewed on their own:

1. *A second program that draws nothing.* **Done** (2027-01-01), see [STATUS.md](STATUS.md#step-5d-1). There is no Vulkan
   in it yet. What the game needs from a renderer besides pictures is there: the window, frames, viewports, and the
   loading of textures and meshes.
2. *The device and the frame:* **Done** (2027-01-01), see [STATUS.md](STATUS.md#step-5d-2). Starting Vulkan, picking a GPU,
   the swap chain, clearing, screenshots, and the message for a PC without Vulkan 1.3. Vulkan Memory Allocator is
   in it too.
3. *Memory and uploads:* **Done** (2027-01-01), see [STATUS.md](STATUS.md#step-5d-3). The per-frame buffers, and uploads.
4. *The switch:* **Done** (2027-01-01), see [STATUS.md](STATUS.md#step-5d-4). The final names of the two programs, and the
   setting that picks one.

*Test:* both programs start from either setting. The clear colour is right on screen and in a screenshot.
Resizing, minimising and changing the mode work, without a message from the validation layers. Mines 1 loads,
runs and quits with nothing drawn.
*The 32-bit build* needs nothing more than the 64-bit SDK, because volk and the allocator come as source.

<a id="step-5e"></a>

**5e: textures, shapes and text. Done** (2027-01-01). In three parts, with shapes first, because textures need something to be drawn on:

1. *Shapes without textures:* **Done** (2027-01-01), see [STATUS.md](STATUS.md#step-5e-1). The first real pipelines,
   viewports and matrices, 12 blend modes, 8 alpha tests, 8 depth tests, and stencil. Lines are one pixel wide: on PC,
   `fdraw_SetLineWidth` does nothing.
2. *Textures:* **Done** (2027-01-01), see [STATUS.md](STATUS.md#step-5e-2). All formats and mipmaps, filters,
   wrapping, anisotropy, and textures the game writes to. Also the other 10 colour functions, and generated texture
   coordinates. No format has to be converted: the compressed ones are a requirement for the graphics card.
3. *Text and the glow around lights:* **Done** (2027-01-01), see [STATUS.md](STATUS.md#step-5e-3). Fog was planned here
   too, but shapes and text never had any.

*Test:* for part 1, a scene of lines and shapes at each 1/16 of a pixel. It shows whether the half pixel is right, and
it has to be right here. For part 2, a scene for every format and filter, and a sheet with every colour function against
every blend mode. In the game: the text, and the shapes of the HUD. The loading screen is a movie with text over it, so it
comes with 5f.

<a id="step-5f"></a>

**5f: movies.** `fmoviedraw_vk.cpp`, next to the Direct3D 9 one.
*Test:* the same frame of a movie in both. The intro plays, can be skipped, and sound stays in step.

<a id="step-5g"></a>

**5g: plain meshes.** Vertex and index buffers, bones, up to 8 lights per vertex, the base pass with its
alpha test, depth bias, and the draw order from `fRenderSort.cpp`. All surface shaders show only their base
texture for now. One vertex shader with a count of lights replaces most of the 54 old ones.
*Test:* scenes with a static mesh, a bot in a fixed pose, and 0 to 8 lights of each kind, some of them too
bright. In the game: the menus, whose rows are meshes, and mines 1 with its bots.

<a id="step-5h"></a>

**5h: materials.** The surface and specular passes, in groups that can be reviewed on their own:

1. opaque, cut-out, translucent and additive
2. two layers, mixed by texture, vertex or polygon
3. detail maps
4. environment reflections
5. shine, and materials that glow or fade with the angle

This is the first piece that depends on equal depth. Scrolling and flipping textures, and the game's tints and
glow, belong here too.
*Test:* one scene per surface shader that retail uses, with a mesh that has it. In the game: mines 1 and 2, and
`wermmorbot2`, which has a shiny material with a second layer.

<a id="step-5i"></a>

**5i: lightmaps.** Up to 8 per material, as many as 4 in one pass, with the masks for depth and
glow, and lightmaps that are switched or animated.
*Test:* a scene for each combination of masks. In the game: mines 1, where most surfaces should now match.

<a id="step-5j"></a>

**5j: fog and render targets.** Render targets with their callbacks, and the full-screen fog pass. Meshes write
the amount of fog into the picture's alpha, and that pass blends towards the fog colour.
*Test:* a scene with fog at several distances, opaque and translucent. A scene that draws into a texture and
shows it, which catches an upside-down picture. In the game: mines 1, mines 3 with its bands of blue
fog, and the TV screens and crowd of the coliseum.

<a id="step-5k"></a>

**5k: shadows.** Shadow maps hold object numbers in a colour texture, not depth. They are drawn first and then
multiplied onto the picture, two at a time. Distant bots get round shadows.
*Test:* scenes with one, two and more shadows on a floor, on a slope and on the bot itself, at each shadow
resolution. In the game: mines 1 with bots.

<a id="step-5l"></a>

**5l: lights per pixel and bump maps.** Point lights and spotlights, projected textures, and shine with bump
maps.
*Test:* a scene for each kind of light, with and without a bump map. In the game: a level where a pillbox has its
searchlight on.

<a id="step-5m"></a>

**5m: point sprites.** Drawn as quads that the vertex shader makes, because GPUs limit the size of points.
*Test:* scenes with sprites of all sizes, partly off screen, sorted and unsorted. In the game: a picture run
with an explosion.

<a id="step-5n"></a>

**5n: liquids and reflections.** Liquid surfaces and meshes, the bump map that is calculated for them every
frame, up to 4 moving reflections, and the clip plane they need.
*Test:* scenes for each kind of liquid. In the game: mines 1 (a reflecting liquid) and mines 3 (molten metal).

<a id="step-5o"></a>

**5o: picture settings.** MSAA 2x, 4x and 8x, render scale, letterboxing, anisotropy, brightness, vsync, and
changing them while the game runs.
*Test:* the scenes and mines 1 again with MSAA, and with a render scale of 2. MSAA is where equal depth, fog in
alpha and edges can go wrong together. Brightness will differ on purpose: it now works in a window as well.

<a id="step-5p"></a>

**5p: every level, and speed.** The full comparison that was put off until now: a picture run of all 58 level
files with both renderers. Then frame times against Direct3D 9, stutter when a pipeline is first needed, a long
session for memory, and a run on a GPU that isn't from NVIDIA. Vulkan becomes the default.
*Test:* every difference above the limit is fixed or listed in STATUS.md. Nothing in the log is reported as
missing.

<a id="step-5q"></a>

**5q: Direct3D goes.** After Vulkan has been the default for a while, and **only when you say so**. The old
backend leaves the build and is marked as replaced. `port/dx9shim/`, `port/shasm/`, `ma_win_dx9.exe` and the
switch go. The last Direct3D 9 pictures are kept as the reference, outside the repository, because they show
retail data.
*Test:* a clean build in 32-bit and 64-bit. The program doesn't load any Direct3D DLL of its own accord.

**Done when:** the game draws through Vulkan only, without Direct3D, `port/dx9shim/` is gone, and it
matches the reference build side by side (shadows, fog, MSAA, render scale, movies, menus).

**Not part of step 5**, so that pictures can be compared: better shadows, merged passes, HDR, and matching the
Xbox versions of the shaders, about 76 of which differ from the PC ones.

<a id="step-5-risks"></a>

### Risks

| Risk | What we do about it |
|---|---|
| The game isn't repeatable enough to compare pictures | It is: 5a found mines 1 identical in each run. Other levels are found out as they are used |
| Flicker or missing light where passes need equal depth | One shared position function. Tested in 5h, and again with MSAA in 5o |
| The old pixel shaders clamp in ways that the documentation doesn't settle, such as before or after colours are interpolated | Scenes with values that are too bright, in 5g and 5l. The old picture decides |
| It only works on NVIDIA | Validation layers in every piece, and another GPU in 5p. A short test on one after 5h would show trouble sooner |
| Stutter from new pipelines | The log counts them from 5e on |
| `fdx8sh.cpp` hides behaviour that isn't in this plan | 5h, 5i, 5l and 5n each begin with reading their part of it. The piece is split again if needed |
| Two renderers have to keep compiling | The interface doesn't change during step 5 |

<a id="step-5-sources"></a>

### Sources

What the approach is based on, besides our own code:

- [Porting Quake 2 to Vulkan](https://kondrak.github.io/posts/2020-09-20-porting-quake2-to-vulkan): an empty
  renderer behind the existing interface first, then function by function with the old picture as the goal
- [Writing an efficient Vulkan renderer](https://zeux.io/2020/02/27/writing-an-efficient-vulkan-renderer/):
  memory, per-frame buffers, one table of textures, and pipelines kept by key
- Khronos on [dynamic state](https://docs.vulkan.org/guide/latest/dynamic_state.html),
  [specialization constants](https://docs.vulkan.org/samples/latest/samples/performance/specialization_constants/README.html),
  [data per draw](https://docs.vulkan.org/samples/latest/samples/performance/constant_data/README.html),
  [invariance](https://docs.vulkan.org/spec/latest/appendices/invariance.html) and
  [semaphores for the swap chain](https://docs.vulkan.org/guide/latest/swapchain_semaphore_reuse.html)
- NVIDIA's [Vulkan dos and don'ts](https://developer.nvidia.com/blog/vulkan-dos-donts)
- [Too many specialization variants](https://flutter.googlesource.com/mirrors/engine/+show/refs/heads/main/impeller/docs/specialization_constants.md),
  a warning from Flutter's renderer
- [Dolphin's ubershaders](https://dolphin-emu.org/blog/2017/07/30/ubershaders/), on stutter when fixed function
  becomes shaders
- The [half pixel](https://www.aras-p.info/blog/2016/04/08/solving-dx9-half-pixel-offset) of Direct3D 9, and the
  [negative viewport height](https://www.saschawillems.de/blog/2019/03/29/flipping-the-vulkan-viewport/)
- Microsoft on [ps.1.x](https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx9-graphics-reference-asm-ps-1-x)

## After step 5

Still tied to Windows or to legacy middleware once the five steps are done.
All of it has to be replaced or made optional before a non-Windows build can
work. None of it is scheduled yet. The engine pieces are candidates for Canine;
the shell is game code.

| Piece | Where | Note |
|---|---|---|
| MFC shell: launcher, settings and dev dialogs | `App/ma/win/` | Includes the program's entry point. Two engine files include MFC headers too: `fdx8loop.cpp` and `fdx8padio.cpp` |
| Win32 window, keyboard and mouse, timing, files and saves | `Lib/Fang2/dx/fdx8*.cpp` | |
| DirectInput and XInput | `fdx8padio.cpp` | |
| `long` | `fangtypes.h` | `cu32` and `cs32` are `long`, which is 64-bit on 64-bit Linux and macOS |
| File names | Throughout | Includes use backslashes and inconsistent case (`Ai\`, `AI\`), which fail on case-sensitive systems |

The inherited game-side work, such as levels past the third and retail data
the port does not use yet, is listed in [`STATUS.md`](STATUS.md).

<a id="first-run"></a>

## Later: convert at first run

Converted scripts are retail data, so they can't be committed or handed out with the
game. In the end, **the game converts them itself the first time it runs, and keeps
them in a cache**:

- **Scripts:** the game calls `fscriptconv` on the player's own master file, and
  `port/scriptconv` leaves the build.
- **The cache** has to notice when the converter or the source data has changed, and
  then make the files again. The build does that by comparing file dates.

Shaders were going to be made the same way. That isn't needed: the Vulkan renderer's are
[our own](#step-5-decisions), so the build compiles them and they come with the game.

<a id="canine-pivot"></a>

## Later: the Canine pivot

Once the port is far enough along, Canine stops imitating Fang2:

- Update the interfaces between caller and callee, both API and ABI, to
  something more modern, and move the callers over.
- Delete the deprecated Fang2 files and clean out what is left of the old
  engine.

Until then, resist improving an interface during a swap. Note the idea here
instead, so swaps stay small and can be compared with the original.

<a id="later-c23"></a>

## Later: C++23

Canine's `.cpp` files are C++23 from the start, so every swap brings one more
section up to date. The rest is not an initial goal: once the port is far
enough along, go through the remaining code one section at a time. Shared
headers can follow when the pivot frees them from having to be C++14.

Worth knowing: from C++20 on, MSVC turns conformance mode on, which rejects old
idioms such as `char *p = "text"`. Passing `/permissive` as well switches it
back off. Canine sources will likely need that for as long as they include
Fang2 headers. In VS 2022 the C++23 flag is `/std:c++23preview`.

## Engine facts worth knowing

- `Lib/Fang2/` is the original engine: a mostly platform-neutral core, `dx/` (shared by
  the Xbox and Windows builds, split by `FANG_PLATFORM_XB` and
  `FANG_PLATFORM_WIN`) and `gc/` (GameCube, not built here). `gc/` is a useful
  reference for what a backend without DirectX has to provide.
- `App/ma/` is the game; `App/ma/win/` is the Windows shell. The other `App/`
  folders are the studio's tools and are not part of the build.
- The source predates the retail disc, so data layouts differ in places. See
  [`retail-data-audit.md`](retail-data-audit.md).

## Risks

- **Two engines at once.** Until the pivot, Canine and Fang2 share types and call
  each other. A type that differs between them corrupts memory without a compile
  error, which is what the forwarding-header rule is there to prevent.
- **Canine is a rewrite, not a clean break.** It contains no Fang2 code, but
  drop-in modules follow Fang2's interfaces closely, include some of its headers
  and don't build without it. Get legal advice before distributing Canine alone.
- **Legal.** The source is proprietary and came with no licence. See the Legal
  section of the [README](../README.md) before distributing any build.
- **Middleware.** The game's build no longer uses Bink or Intel JPEG, but copies of these proprietary
  binaries are still in this repository. Bink's replacement, FFmpeg, doesn't come with the game.
  OpenAL Soft does, and is under the LGPL, so keep it a separate DLL with its licence alongside.
