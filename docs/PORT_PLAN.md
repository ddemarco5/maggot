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

Later, once the port is far enough along: [C++23 compliance](#later-c23), one
section of the codebase at a time.

## What changes from metal-arms-pc

| | metal-arms-pc | maggot |
|---|---|---|
| Aim | Faithful "hypothetical 2003 PC port" | Modern, portable codebase |
| Build | Generated VS2022 projects | CMake |
| Architecture | 32-bit only | 64-bit |
| Graphics | DX8 calls mapped onto Direct3D 9 | DX8 calls mapped onto Vulkan |
| 64-bit and Vulkan | Left to a later, separate project | Two of the first three steps |

What carries over: retail Xbox data is still ground truth, game logic still
runs on the fixed 60 Hz tick, and the port's fixes all stay. None of the three
steps below is meant to change how the game looks or plays, so the inherited
32-bit Direct3D 9 build is the reference to compare against.

## Step 1: compile with CMake

Reproduce today's 32-bit build first and change nothing else, so any difference
is the build system's fault.

**To carry over** (settings live in `port/projgen/genvcx.ps1` and
`regen.ps1`):

- Three targets: `smallamx` (3 sources, static), `fang2win` (136, static) and
  `ma_win` (282, MFC executable). The `*_src.txt` lists in `port/projgen/` are
  the source of truth for what is compiled; much of `App/` and `Lib/` is not.
- Compiler settings the 2003 code relies on: conformance mode off,
  `/Zc:wchar_t-`, multi-byte character set, exceptions off, MFC as a DLL
  (`_AFXDLL`), and the `_FANGDEF_*` defines.
- The language standard. Today's projects set none, so they get MSVC's C++14
  default. Set that explicitly and leave it there.
- `/SAFESEH:NO`, because the bundled Bink and Intel JPEG libraries have no
  SAFESEH data. It applies to 32-bit only.
- Shader generation as a build step: compile `port/shasm/shasm.cpp` as a host
  tool, then assemble 68 pixel and 55 vertex shaders. Today this is a separate
  script with the VS2022 Community path written into it.
- Staging `binkw32.dll`, `soft_oal.dll` and `data\quitword.tga` beside the
  executable.

**For cross-platform use later:** keep Windows-only sources, libraries and
flags in clearly separated blocks. A non-Windows build cannot link until the
pieces under [After step 3](#after-step-3) are replaced, so it is not part of
this step.

**Done when:** a clean checkout configures, builds and links Debug and Release
through CMake alone, and the result runs like the old build. Then `msvc/` and
`port/projgen/` can go.

## Step 2: compile as 64-bit

Compiling is only half of it. Casting a pointer through `u32` is a warning
(C4311, C4312), not an error, so code can build cleanly and then crash. Treat
this as two milestones: **2a** it compiles and links, **2b** it runs.

### In the way of compiling and linking (2a)

| What | Where |
|---|---|
| Inline `__asm`, which MSVC does not support for x64 | Nine files in `Lib/Fang2/dx/`: `fdx8cpu.cpp`, `fdx8timer.cpp`, and the `fdx8math*.inl` and `fdx8gcmath_*.inl` headers. About 130 lines mention it, mostly in the vector, matrix and quaternion maths, which can become intrinsics or plain C++ |
| Crash logger reads 32-bit registers | `port/crashlog/crashlog.cpp` (`Eip`, `Ebp`, `IMAGE_FILE_MACHINE_I386`) |
| Bink, 32-bit only: movies | `Lib/Bink/binkw32.lib`, used by `fdx8movie2.cpp`. No 64-bit Windows copy in the tree; needs a stub or a replacement decoder |
| Intel JPEG, 32-bit only: screenshots | `App/ma/win/ijl15l.lib`, used by `ScreenGrab.cpp` |
| OpenAL Soft DLL is the Win32 build | `port/openal/`. Loaded at run time, so it does not block linking, but sound falls back to DirectSound until a 64-bit DLL is added |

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
- the AI graph (`App/ma/Ai/AIGraph.cpp`)

**The script VM stores pointers in 32-bit cells.** Two separate problems:

- `Lib/SmallAMX/amx.c` relocates jump targets and native function addresses
  into 32-bit slots in the script image.
- Script natives pass engine objects to scripts as raw pointers cast to
  `cell`: roughly 300 casts across `App/ma` and `Lib/Fang2` (for example
  `Actor.cpp:413`). Retail's compiled scripts use 4-byte cells, so cells
  cannot simply be widened. A handle table is the obvious replacement.

**General pointer arithmetic through `u32`**, notably in `flinklist.cpp`,
`fang.cpp`, `fvis.cpp`, `fheap.cpp` and the collision code.

**`long` is 64-bit on 64-bit Linux and macOS** but not on Windows.
`fangtypes.h` defines `cu32` and `cs32` as `long`, which will be wrong there.

**Done when:** the x64 build loads retail data and plays level 1 like the
32-bit build.

## Step 3: DX8 -> Vulkan shim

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

**Done when:** the game draws through Vulkan without the system's Direct3D
runtime, and matches the reference build side by side (shadows, fog, MSAA,
render scale, movies, menus).

## After step 3

Still tied to Windows or to legacy middleware once the three steps are done.
All of it has to be replaced or made optional before a non-Windows build can
work. None of it is scheduled yet.

| Piece | Where | Note |
|---|---|---|
| MFC shell: launcher, settings and dev dialogs | `App/ma/win/` | Includes the program's entry point. Two engine files include MFC headers too: `fdx8loop.cpp` and `fdx8padio.cpp` |
| Win32 window, keyboard and mouse, timing, files and saves | `Lib/Fang2/dx/fdx8*.cpp` | |
| DirectInput and XInput | `fdx8padio.cpp` | |
| DirectSound | `fdx8audio.cpp` | OpenAL Soft already covers sound output; this is the fallback |
| Bink | `fdx8movie2.cpp` | May be settled in step 2 |
| File names | Throughout | Includes use backslashes and inconsistent case (`Ai\`, `AI\`), which fail on case-sensitive systems |

The inherited game-side work, such as levels past the third and retail data
the port does not use yet, is listed in [`STATUS.md`](STATUS.md).

<a id="later-c23"></a>

## Later: C++23

Not an initial goal. Once the port is far enough along, go through the codebase
one section at a time and bring each up to C++23. Until then, the steps above
neither require it nor convert old code towards it.

Worth knowing for that work: from C++20 on, MSVC turns conformance mode on,
which rejects old idioms such as `char *p = "text"`. Passing `/permissive` as
well switches it back off, so a section can change standard first and become
conforming second. In VS 2022 the flag is `/std:c++23preview`.

## Engine facts worth knowing

- `Lib/Fang2/` is the engine: a mostly platform-neutral core, `dx/` (shared by
  the Xbox and Windows builds, split by `FANG_PLATFORM_XB` and
  `FANG_PLATFORM_WIN`) and `gc/` (GameCube, not built here). `gc/` is a useful
  reference for what a backend without DirectX has to provide.
- `App/ma/` is the game; `App/ma/win/` is the Windows shell. The other `App/`
  folders are the studio's tools and are not part of the build.
- The source predates the retail disc, so data layouts differ in places. See
  [`retail-data-audit.md`](retail-data-audit.md).

## Risks

- **Legal.** The source is proprietary and came with no licence. See the Legal
  section of the [README](../README.md) before distributing any build.
- **Middleware.** Bink and Intel JPEG are proprietary binaries that ship in
  this repository. Replacing them for 64-bit is also the chance to remove them.
