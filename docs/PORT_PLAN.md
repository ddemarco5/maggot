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
32-bit Direct3D 9 build is the reference to compare against.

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
  `Lib/Fang2/dx/fdx8.cpp` calls them by name and in order.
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
| Movies | `fmovie2.h`, `dx/fdx8movie2.cpp` | Bink is 32-bit only | Canine, in [step 4](#step-4), using [FFmpeg](#ffmpeg) |
| Renderer | `dx/fdx8sh`, `dx/fdx8tex`, `dx/fdx8vid`, `dx/fdx8mesh`, `dx/fdx8draw` and others | Written against DirectX 8 | Canine, in [step 5](#step-5) |
| Sound | `faudio`, `dx/fdx8audio.cpp`, `dx/fdx8openal.cpp` | Tied to Windows, and over 5,300 lines | Canine, after [step 4](#step-4). See [OpenAL Soft](#openal) |
| Heaps and pools | `fheap`, `fres`, `fdatapool`, `dx/fDX8AMem` | Addresses kept or compared as `u32` | Decide when there; much of it looks simple |
| Collision | `fcoll_*`, `fmesh_coll`, `dx/fdx8mesh_coll` | Pointer arithmetic through `u32`; reads packed retail data | Decide when there |
| Linked lists | `flinklist` | Pointer plus a byte offset, cast through `s32` | Simple fix in Fang2 |

<a id="libraries"></a>

## Third-party libraries

Checked on 2026-12-31. OpenAL Soft and FFmpeg sit behind Canine modules, so the
game never calls them directly.

<a id="openal"></a>

### Sound: OpenAL Soft

**The OpenAL in the tree is already the modern one.** `port/openal/` holds
[OpenAL Soft](https://github.com/kcat/openal-soft/releases/tag/1.25.2) 1.25.2,
the latest stable release. But its DLL is 32-bit only, so the 64-bit build falls back to
DirectSound.

- **[Step 4](#step-4)** replaces that DLL with ones we build ourselves, in 32-bit and 64-bit.
  The source of the same version is in `dep_src/openal-soft-1.25.2`.
- **Later:** move the sound module to Canine. `dx/fdx8audio.cpp` is over 5,300 lines
  and mixes OpenAL with DirectSound, so it comes after step 4, which removes DirectSound.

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

This is from reading the disc's file headers and FFmpeg's source. No movie has
been decoded yet, so **decode all 39 first**, before writing any engine code.

What it takes:

- **More than libavcodec.** The `.bik` container is read by libavformat, and
  both need libavutil. Converting the picture to RGB and the sound to what
  OpenAL accepts can be done with libswscale and libswresample, or by us.
- **A Canine module behind `fmovie2.h`**, keeping its functions as they are. The
  existing code that draws a frame to the screen can mostly be reused.
- **Our own timing.** Bink decides when the next frame is due, skips late frames
  and keeps sound in step. FFmpeg only decodes, so Canine has to do this, using
  the sound position as the clock. This is the main part of the work.
- **Sound through OpenAL.** Bink plays its sound through DirectSound today.

Which build to use:

- **Version:** 9.1, the latest stable release (2026-11-20). The source is in
  `dep_src/ffmpeg-9.1`.
- **Our own build, with just the Bink parts:** the `bink` demuxer and the `bink` and
  `binkaudio_dct` decoders. It is far smaller than a full one. FFmpeg can be
  built with MSVC, but its `configure` is a shell script, so that also takes `sh` and `make`.
- **Licence:** FFmpeg is LGPL 2.1 or later by default. Keep it that way: build
  without `--enable-gpl` and `--enable-nonfree`, link to it as DLLs, and follow
  the [project's checklist](https://ffmpeg.org/legal.html) when distributing.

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

The game depends on two DLLs that only exist here as 32-bit: OpenAL Soft for sound, and Bink for
movies. So the 64-bit build uses DirectSound and plays no movies. This step builds
[OpenAL Soft](#openal) and [FFmpeg](#ffmpeg) from source as shared libraries, each in 32-bit and
64-bit, and plays the movies with FFmpeg instead of Bink.

The sources are in `dep_src`, and the DLLs go to `shared_libs/x86` and `shared_libs/x64`. Both folders
are beside the repository, so `BUILD.md` has to say how to make the DLLs. The game's build
copies the ones of the right width beside the exe.

| Piece | What | State |
|---|---|---|
| 4a | Build OpenAL Soft and use it in both builds, instead of the DLL in `port/openal/` | Not started |
| 4b | Build libavcodec and libavformat, with the libavutil they need. Decode all 39 retail movies with them, outside the game | Not started |
| 4c | Play movies with them, from a Canine module behind `fmovie2.h`, and take Bink out of the build | Not started |
| 4d | Remove DirectSound, so that OpenAL is the only way to play sound | Not started |

**DirectSound goes last**, because Bink plays its sound through it. Two things rely on it today:

- **The fallback** for when OpenAL doesn't start. After 4d the game runs without sound then, and the
  log says why. It must not stop or crash.
- **The "Classic" choice in the sound settings.** It goes too, and a saved `Classic` setting
  becomes `Automatic`.

**Done when:** both builds play sound through our OpenAL Soft and all movies through FFmpeg, with
picture and sound in step, and Bink and DirectSound are out of the build.

<a id="step-5"></a>

## Step 5: a Vulkan renderer

**The rendering backend is rewritten for Vulkan. There is no shim.** An earlier version of this
plan put a DX8 to Vulkan translation layer, such as DXVK, under the old code. Vulkan is the
goal, so that would be work to throw away later.

The engine is written against the DirectX 8 API. Today `port/dx9shim/` maps that onto
Direct3D 9. Nearly all of it is in `Lib/Fang2/dx/`: about 26,000 lines in a dozen files, the
largest being `fdx8sh.cpp`, `fdx8tex.cpp` and `fdx8vid.cpp`. The new backend goes in Canine, under
the [rules for a swap](#canine).

What makes it involved:

- **Shaders.** The 123 shaders are ps.1.1/vs.1.1 assembly, which `port/shasm` turns into bytecode
  for Direct3D 9. Vulkan needs them as SPIR-V.
- **Fixed-function drawing.** The engine also draws without shaders, and sets fog, alpha
  test, texture stages and other states one at a time. Vulkan has none of that: it needs
  shaders for everything, and most states fixed in advance in pipelines.
- **What the driver does now.** Memory, uploads, synchronisation and the swap chain become
  our job.
- **Direct3D outside the backend.** Some files in the engine's core and in the game's Windows shell
  use Direct3D names too, such as `fDataStreaming.cpp` and `VidMode.cpp`.
- **The inherited extras.** MSAA, render scale and shadows use Direct3D 9 features, such as
  `StretchRect`, that the original engine didn't have.

`Lib/Fang2/gc/`, the GameCube version, shows what a backend without DirectX has to provide.

This is too big to review as one change. **Split it into pieces when it starts**, and decide then:

- whether the Direct3D 9 renderer stays selectable until Vulkan matches it, so that the two can be
  compared
- the lowest Vulkan version to support
- how the shaders are converted

**Done when:** the game draws through Vulkan only, without Direct3D, `port/dx9shim/` is gone, and it
matches the reference build side by side (shadows, fog, MSAA, render scale, movies, menus).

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
game. Shaders don't have that problem, but the Vulkan renderer will want them in
another format. In the end, **the game makes both itself the first time it runs, and
keeps them in a cache**:

- **Scripts:** the game calls `fscriptconv` on the player's own master file, and
  `port/scriptconv` leaves the build.
- **Shaders:** generating them moves out of the build and into the game in the same
  way.
- **The cache** has to notice when the converter or the source data has changed, and
  then make the files again. The build does that by comparing file dates.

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
- **Middleware.** Bink and Intel JPEG are proprietary binaries that ship in
  this repository. [Step 4](#step-4) is the chance to remove Bink. Its replacement, FFmpeg,
  is under the LGPL, like OpenAL Soft, so keep both as separate DLLs with their licences
  alongside.
