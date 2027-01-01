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
| Graphics | DX8 calls mapped onto Direct3D 9 | DX8 calls mapped onto Vulkan |
| 64-bit and Vulkan | Left to a later, separate project | Two of the first four steps |

What carries over: retail Xbox data is still ground truth, game logic still
runs on the fixed 60 Hz tick, and the port's fixes all stay. None of the four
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
| It is the script VM | Canine, using [Pawn](#pawn) |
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
| Script VM | `Lib/SmallAMX/`, `FScript*` | Keeps pointers in 32-bit cells, and the VM dates from 2002 | Canine: [current Pawn](#pawn), a converter for retail's scripts, and the handle table |
| Data loaders | `dx/fdx8load`, `Fworld`, `fvis`, `fshaders`, `fanim`, `fcamanim`, `fgamedata`, `fsndfx`, `ftext` (fonts) | Use the file as the live struct, with 4-byte pointers inside | Canine: read the disc layout, build separate native structs |
| CPU detection | `fcpu.h`, `dx/fdx8cpu.cpp` | Was inline assembly that still tested for an 8086, 286 and 386 | Canine. **Done**, see [STATUS.md](STATUS.md#step-2a) |
| Timer | `ftimer.h`, `dx/fdx8timer.cpp` | Tied to Windows. Its assembly is gone | Canine, early |
| Aligned pool, random numbers, system info | `falignedpool`, `fmath_rand`, `fsysinfo` | Small and easy to check | Canine, early |
| Movies | `fmovie2.h`, `dx/fdx8movie2.cpp` | Bink is 32-bit only | Canine, using [FFmpeg](#libraries) |
| Sound | `faudio`, `dx/fdx8audio.cpp`, `dx/fdx8openal.cpp` | Still carries DirectSound | Canine, after movies. See [Libraries](#libraries) |
| Heaps and pools | `fheap`, `fres`, `fdatapool`, `dx/fDX8AMem` | Addresses kept or compared as `u32` | Decide when there; much of it looks simple |
| Collision | `fcoll_*`, `fmesh_coll`, `dx/fdx8mesh_coll` | Pointer arithmetic through `u32`; reads packed retail data | Decide when there |
| Linked lists | `flinklist` | Pointer plus a byte offset, cast through `s32` | Simple fix in Fang2 |

<a id="libraries"></a>

## Third-party libraries

Checked on 2026-12-31. OpenAL Soft and FFmpeg sit behind Canine modules, so the
game never calls them directly.

### Sound: OpenAL Soft

**The OpenAL in the tree is already the modern one.** `port/openal/` holds
[OpenAL Soft](https://github.com/kcat/openal-soft/releases/tag/1.25.2) 1.25.2,
the latest stable release, so there is no old library to replace. The legacy
part is what surrounds it: a DirectSound path that is still the fallback, and a
DLL that is 32-bit only.

What is left to do:

1. **Add a 64-bit OpenAL Soft** in step 2. Look first in
   `openal-soft-1.25.2-bin.zip`, the release our 32-bit DLL came from; whether it
   also holds a 64-bit one has not been checked. If not, build it from source.
   Keep it as a separate DLL, which also suits its LGPL licence.
2. **Make OpenAL the only path** and remove DirectSound. Movies have to move
   first: Bink plays its sound through DirectSound today.
3. **Move the sound module to Canine.** `dx/fdx8audio.cpp` is over 5,300 lines
   and mixes both backends, so this is not an early candidate.

Update the library with normal releases rather than its rolling pre-releases.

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
- **Sound through OpenAL**, which is what lets DirectSound go.

Which build to use:

- **Version:** 9.1 is the latest stable release (2026-11-20). Pin one version.
- **Licence:** FFmpeg is LGPL 2.1 or later by default. Keep it that way: build
  without `--enable-gpl` and `--enable-nonfree`, link to it as DLLs, and follow
  the [project's checklist](https://ffmpeg.org/legal.html) when distributing.
- **Source:** FFmpeg ships source only, and links to third-party Windows builds.
  Our own build with just the Bink parts would be far smaller. Either way we need
  32-bit as well as 64-bit if this swap is to be tested before the move to x64.

### Scripts: Pawn

Pawn 4.2.7707 (October 2026) is the latest release. Development has moved to
[Codeberg](https://codeberg.org/compuphase/pawn); the GitHub repository is
archived. The licence is Apache 2.0, with an exception that allows static
linking. The plan for it is in [step 3](#pawn).

## Step 1: compile with CMake

**State:** done on 2026-12-31. [`STATUS.md`](STATUS.md#step-1-cmake) has what was
checked. The old projects and scripts named below have been removed.

Reproduce the inherited 32-bit build first and change nothing else, so any difference
is the build system's fault.

**To carry over** (settings live in `port/projgen/genvcx.ps1` and
`regen.ps1`):

- Three targets: `smallamx` (3 sources, static), `fang2win` (136, static) and
  `ma_win` (282, MFC executable). The `*_src.txt` lists in `port/projgen/` are
  the source of truth for what is compiled; much of `App/` and `Lib/` is not.
- Compiler settings the 2003 code relies on: conformance mode off,
  `/Zc:wchar_t-`, multi-byte character set, exceptions off, MFC as a DLL
  (`_AFXDLL`), and the `_FANGDEF_*` defines.
- The language standard. The old projects set none, so they got MSVC's C++14
  default. Set that explicitly, per target, so Canine can use C++23 later.
- `/SAFESEH:NO`, because the bundled Bink and Intel JPEG libraries have no
  SAFESEH data. It applies to 32-bit only.
- Shader generation as a build step: compile `port/shasm/shasm.cpp` as a host
  tool, then assemble 68 pixel and 55 vertex shaders. In the old build this is a
  separate script with the VS2022 Community path written into it.
- Staging `binkw32.dll`, `soft_oal.dll` and `data\quitword.tga` beside the
  executable.

**For cross-platform use later:** keep Windows-only sources, libraries and
flags in clearly separated blocks. A non-Windows build cannot link until the
pieces under [After step 4](#after-step-4) are replaced, so it is not part of
this step.

**Canine is not part of this step.** Its target is added with its first module,
in step 2. Just don't build in anything that assumes one engine library.

**Done when:** a clean checkout configures, builds and links Debug and Release
through CMake alone, and the result runs like the old build. Then `msvc/` and
`port/projgen/` can go.

## Step 2: compile as 64-bit

Compiling is only half of it. Casting a pointer through `u32` is a warning
(C4311, C4312), not an error, so code can build cleanly and then crash. Treat
this as two milestones: **2a** it compiles and links, **2b** it runs.

This step is only about getting the game running as a 64-bit program. The script VM
keeps its 32-bit cells until [step 3](#pawn), which the [2 GB limit](#2gb-limit)
should make possible.

This is where Canine starts. For each blocker below, use the table in
[When code moves to Canine](#when-code-moves-to-canine) to decide between a fix
in place and a rewrite.

**Swap modules while the build is still 32-bit.** Loaders that separate disc and
memory layouts and maths without assembly both work in a 32-bit build too. Each
swap can then be checked against the reference build on its own, before the switch
to x64 changes everything at once.

### In the way of compiling and linking (2a)

**State:** done on 2026-12-31. [`STATUS.md`](STATUS.md#step-2a) has what changed and
what was checked. The stand-ins below stay until their replacements arrive.

| What | Where |
|---|---|
| Inline `__asm`, which MSVC does not support for x64 | Gone. The maths and CPU detection are in Canine, and the timer uses an intrinsic |
| Crash logger read 32-bit registers | Fixed in `port/crashlog/crashlog.cpp` |
| Bink, 32-bit only: movies | `Lib/Bink/binkw32.lib`, used by `fdx8movie2.cpp`. In 64-bit, `fdx8movie2_none.cpp` stands in and plays nothing, until [FFmpeg](#libraries) in Canine replaces both |
| Intel JPEG, 32-bit only: screenshots | `App/ma/win/ijl15l.lib`, used by `ScreenGrab.cpp`. 64-bit saves TGA instead |
| OpenAL Soft DLL is the Win32 build | `port/openal/`. Loaded at run time, so it does not block linking, but sound falls back to DirectSound until a [64-bit DLL](#libraries) is added |

### In the way of running (2b)

**Retail data files contain 32-bit pointers.** Compiled assets are the
engine's in-memory structs, saved from a 32-bit build. The loaders cast the
file onto a C++ struct and turn stored offsets into pointers in place. With
8-byte pointers those structs change size and stop matching the disc. Seen so
far in:

- meshes (`fdx8load.cpp`), worlds (`Fworld.cpp`), shader registers
  (`fshaders.cpp`)
- animation and camera animation (`fanim.cpp`, `fcamanim.cpp`)
- game data tables (`fgamedata.cpp`), sound effects (`fsndfx.cpp`)
- visibility data (`fvis.cpp`), fonts (`ftext.cpp`)
- the AI graph (`App/ma/Ai/AIGraph.cpp`)

The engine loaders go to Canine. The AI graph is game code, so it is fixed
where it is, in the same way. Canine only describes and checks its file.

**Game data tables assumed structs have no gaps.** Fixed in
[piece 2](STATUS.md#step-2b-2). 90 tables in the game describe a struct field by
field, and `fgamedata.cpp` wrote the fields back to back. In 64-bit the compiler
leaves gaps so that pointers sit on 8-byte addresses, and the copying code now leaves
the same ones. A new table needs `sizeof` of the real type for each pointer, and
`FGAMEDATA_FLAGS_STRUCT_END` on the last field of a struct inside the struct.

**General pointer arithmetic through `u32`**, notably in `flinklist.cpp`,
`fang.cpp`, `fheap.cpp` and the collision code. Many of these are simple fixes
in place.

**`long` is 64-bit on 64-bit Linux and macOS** but not on Windows.
`fangtypes.h` defines `cu32` and `cs32` as `long`, which will be wrong there.

<a id="2b-pieces"></a>

#### The pieces

2b is done in eight pieces, with the third split in two, roughly in the order the game
needs them as it starts. Each is reviewed and committed on its own.

| # | Piece | Main files | State |
|---|---|---|---|
| 1 | The [2 GB limit](#2gb-limit), the shared file reader in Canine, textures and fonts | `CMakeLists.txt`, `dx/fdx8tex.cpp`, `ftext.cpp` | Done. See [STATUS.md](STATUS.md#step-2b-1) |
| 2 | Game data tables: the file layout and the gaps, fixed in the shared copying code rather than table by table | `fgamedata.cpp` | Done. See [STATUS.md](STATUS.md#step-2b-2) |
| 3a | Meshes, and the collision data in them | Canine's `mesh/fmeshload.cpp`, `dx/fdx8load.cpp`, `fshaders.cpp`, `fRenderSort.cpp` | Done. See [STATUS.md](STATUS.md#step-2b-3a) |
| 3b | Shader registers. They hold pointers in 32-bit slots, so the slots have to widen. Also [moves to Canine](#3b-moves) | `fsh.h`, `fshaders.cpp`, `dx/fdx8sh.cpp`, `Fmesh.cpp`, `fRenderSort.cpp` | Put off: comes after the other pieces, and before the 2 GB limit is lifted |
| 4 | Animations and camera animations | Canine's `anim/fanimload.cpp`, `fanim.cpp`, `fcamanim.cpp` | Done. See [STATUS.md](STATUS.md#step-2b-4) |
| 5 | World and visibility data | Canine's `world/fworldload.cpp`, `fresload.cpp`, `Fworld.cpp`, `fvis.cpp` | Done. See [STATUS.md](STATUS.md#step-2b-5) |
| 6 | Sound banks, sound effects and particles | Canine's `sound/fsndfxload.cpp` and `particle/fparticleload.cpp`, `dx/fdx8audio.cpp`, `fsndfx.cpp`, `fparticle.cpp` | Done. See [STATUS.md](STATUS.md#step-2b-6) |
| 7 | AI pathfinding data. A level should mostly run from here | Canine's `disc/fdisc_aigraph.cpp`, `App/ma/Ai/AIGraph.cpp`, `AIMain.cpp` | Done, awaiting review. See [STATUS.md](STATUS.md#step-2b-7) |
| 8 | Pointers cut to 32 bits: about 1,230 lines in 124 files, so several commits. The script natives' casts wait for [step 3](#pawn). Also the heap's default alignment, which is 4 bytes | Throughout | Next |

More may turn up as the game gets further.

<a id="3b-moves"></a>

**Moves to Canine in piece 3b.** Piece 3a left new code in Fang2's `fshaders.cpp`:
`fshaders_ReadRegisters` and the code around it, which checks a mesh file's shader
registers and builds what they refer to. 3b reworks those registers anyway, so it
moves this to Canine at the same time. What `dx/fdx8load.cpp` does with registers and
material hashes goes along, if it can be rewritten as part of that. The TODO in
`fmeshload.cpp` lists it.

**How the loaders are fixed (pieces 1 to 7).** Canine describes each file's layout
as it is on disc, with 4-byte offsets where the old structs had pointers, and
reads it with bounds checks. The loader then fills Fang2's existing struct from
that instead of treating the file as the struct. Where that takes much new code, as for
meshes, it goes in Canine too, and the old Fang2 file keeps the rest until it is
rewritten there. The 32-bit build uses the same
code, so old and new loading can be compared there on retail's data. The AI graph
is game code and is fixed in `App/ma`.

<a id="2gb-limit"></a>

**The 2 GB limit is temporary.** The 64-bit game is linked with
`/LARGEADDRESSAWARE:NO`, which keeps all of its memory below 2 GB, where a pointer
cut to 32 bits still works. Without it the game crashes in its first memory
allocation, before any loader runs. It hides the cut pointers rather than fixing
them, so new code must not rely on it. It stays until the end of
[step 3](#pawn): even with every other cut pointer fixed, scripts still hold
objects in 32-bit cells.

**Done when:** the x64 build loads retail data and plays level 1 like the
32-bit build, with the 2 GB limit still on.

<a id="pawn"></a>

## Step 3: move the script VM to Pawn

SmallAMX is the 2002 runtime of a language called Small, which was later renamed
[Pawn](https://www.compuphase.com/pawn/pawn.htm) and is still maintained. Canine
uses current Pawn as its script runtime instead of rewriting the old one. It
comes after step 2, once the game runs as 64-bit. The 32-bit build still works
then, so both runtimes can be compared there first.

**The catch:** current Pawn cannot load the disc's scripts as they are. It
accepts only compiled-file version 11. All 200 retail scripts are version 5, and
their source is not in this repository, so they can't simply be recompiled.

**The way round it:** convert each script as it loads. Retail uses only 55
different instructions, and each one has a match in Pawn 4.2 or a short
replacement. Checked on 2026-12-31 by reading Pawn's source and decoding all 200
scripts: every jump, call, case table and address passes the checks Pawn makes
when it loads a file, and every native function they call is registered. No
converted script has been run yet.

1. **Add Pawn 4.2** in its own folder under `Lib/Canine/`, unmodified and built as
   C. Only the runtime (`amx.c` and its headers) is needed; retail's scripts use
   none of Pawn's own function libraries. Set `PAWN_CELL_SIZE` to 32 explicitly,
   because 64-bit builds default to 64 and retail's scripts need 32.
2. **Write the converter** in Canine. It has to:
   - unpack the compressed code, and build the new header and name table;
   - renumber the instructions, and drop the line-number ones. `STACK` leaves a
     different value in a register than it used to, but no retail script reads it;
   - make jumps, calls and case tables relative instead of absolute;
   - put a `HALT` at address 0, where Pawn 4 returns to when a script function
     ends. Retail's scripts have a function there.
3. **Adapt `FScript*`** to the new interface:
   - arguments are pushed one by one before `amx_Exec`;
   - a script won't start if any native it lists is unregistered, so missing
     ones need a stub that reports and returns 0, as today;
   - `amx_GetAddr` is gone, so Canine supplies its own. Converted scripts pass
     natives an offset into script data, where Pawn 4's compiler passes an
     address.
4. **Replace pointers with handles.** Pawn does not solve this one: natives still
   pass engine objects through 32-bit cells. See [below](#script-pointers).
5. **Compare the two runtimes.** Run all 200 scripts through both with stub
   natives, and check that they make the same calls with the same arguments.
   Then play level 1, 32-bit and 64-bit.
6. **Remove the [2 GB limit](#2gb-limit)** from the 64-bit build, and check that
   nothing else still depended on it.

**Done when:** both builds run retail's scripts on Pawn, the comparison matches,
SmallAMX is out of the build, and the x64 build plays level 1 without the 2 GB
limit.

**Watch for:** Pawn's own CMake file forces a 32-bit build on macOS, citing 64-bit
issues. Test 32-bit cells in a 64-bit program early.

**Left for later:** new scripts written for Pawn 4. They would need natives to
accept addresses as well as offsets.

<a id="script-pointers"></a>

### Pointers in script cells

The VM stores pointers in 32-bit cells. Two separate problems:

- `Lib/SmallAMX/amx.c` relocates jump targets and native function addresses
  into 32-bit slots in the script image.
- Script natives pass engine objects to scripts as raw pointers cast to
  `cell`: roughly 300 casts, nearly all in three files (`MAScriptTypes.cpp`,
  `FScriptTypes.cpp` and `Actor.cpp`). Retail's compiled scripts use 4-byte
  cells, so cells cannot simply be widened. A handle table is the obvious
  replacement.

Moving to Pawn solves the first: it stores native addresses in two halves and
keeps jumps relative. The second is still ours to fix. The handle table goes in
Canine; the natives in `App/ma` stay there and switch from casts to handles.
Retail's files on disc stay as they are.

## Step 4: DX8 -> Vulkan shim

The engine is written against the DirectX 8 API. Today `port/dx9shim/` maps
that onto Direct3D 9: the DX8 type names are aliases for the DX9 ones, and
calls whose signatures changed go through `fdx9_*` helpers.

Two things the replacement has to deal with:

- **The engine is no longer pure DX8.** About 150 lines in 11 files in
  `Lib/Fang2/dx/` call the `fdx9_*` helpers or use D3D9 names directly, most
  of them in `fdx8sh.cpp`, `fdx8tex.cpp` and `fdx8mesh.cpp`. Some rely on
  D3D9 features with no direct DX8 match, such as `StretchRect` in
  `fdx8vid.cpp` for resolving MSAA.
- **It relies on the fixed-function pipeline and shader model 1.** The 123
  shaders are ps.1.1/vs.1.1 bytecode from `port/shasm`, which also inserts the
  `dcl` instructions that Direct3D 9 wants and DX8 does not have.

**Open decision: which shim.** The leading candidate is
[DXVK](https://github.com/doitsujin/dxvk), which translates Direct3D to Vulkan
and can be built natively outside Windows. Check its current state when this
step starts. Two ways to use it:

| | For | Against |
|---|---|---|
| Its Direct3D 8 front end | A true DX8 -> Vulkan path; `dx9shim` goes away | The D3D9 calls above have to be turned back into DX8, and the shaders too |
| Its Direct3D 9 front end, under the existing `dx9shim` | Little or no engine change | Keeps the DX8-on-9 layer, so there are two layers of translation |

The renderer stays in Fang2 for this step unless the chosen shim forces a
rewrite. If it does, that part goes to Canine under the same rules.

**Done when:** the game draws through Vulkan without the system's Direct3D
runtime, and matches the reference build side by side (shadows, fog, MSAA,
render scale, movies, menus).

## After step 4

Still tied to Windows or to legacy middleware once the four steps are done.
All of it has to be replaced or made optional before a non-Windows build can
work. None of it is scheduled yet. The engine pieces are candidates for Canine;
the shell is game code.

| Piece | Where | Note |
|---|---|---|
| MFC shell: launcher, settings and dev dialogs | `App/ma/win/` | Includes the program's entry point. Two engine files include MFC headers too: `fdx8loop.cpp` and `fdx8padio.cpp` |
| Win32 window, keyboard and mouse, timing, files and saves | `Lib/Fang2/dx/fdx8*.cpp` | |
| DirectInput and XInput | `fdx8padio.cpp` | |
| DirectSound | `fdx8audio.cpp` | OpenAL Soft already covers sound output; this is the fallback. Can go once movies no longer use it |
| Bink | `fdx8movie2.cpp` | Goes in step 2 if FFmpeg replaces it there |
| File names | Throughout | Includes use backslashes and inconsistent case (`Ai\`, `AI\`), which fail on case-sensitive systems |

The inherited game-side work, such as levels past the third and retail data
the port does not use yet, is listed in [`STATUS.md`](STATUS.md).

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
  this repository. Replacing them for 64-bit is also the chance to remove them.
  Their replacements bring LGPL terms instead (OpenAL Soft and FFmpeg), so keep
  both as separate DLLs with their licences alongside.
