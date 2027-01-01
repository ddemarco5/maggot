# Status and handoff

Read this first when picking the work back up. [`PORT_PLAN.md`](PORT_PLAN.md)
holds the goals and the steps; this file holds where things actually stand.

## Where the fork stands

Forked from metal-arms-pc at `ae8acae`. The build is now CMake with Visual
Studio 2026, and Canine has replaced [some of the engine](#canine-modules). The rest
is still upstream's code on Direct3D 9. The game runs as 32-bit and 64-bit. **The
32-bit build is the reference.** For drawing, the original Direct3D 8 code
[goes before it](PORT_PLAN.md#step-5-truth).

| # | Step | State |
|---|---|---|
| 1 | Compile with CMake | **Done** (2026-12-31). See [what was checked](#step-1-cmake) |
| 2 | Compile as 64-bit | **Done** (2026-12-31). See [2a, compile and link](#step-2a), and the pieces of 2b, make it run: [1](#step-2b-1), [2](#step-2b-2), [3a](#step-2b-3a), [3b](#step-2b-3b), [4](#step-2b-4), [5](#step-2b-5), [6](#step-2b-6), [7](#step-2b-7) and [8](#step-2b-8) |
| 3 | Move the script VM to [Pawn](PORT_PLAN.md#pawn) | **Done** (2026-12-31). See [3a, converting the scripts](#step-3a), [3b, running them on Pawn](#step-3b), [3c, handles instead of pointers](#step-3c), and [3d, lifting the 2 GB limit](#step-3d) |
| 4 | [Our own OpenAL and FFmpeg libraries](PORT_PLAN.md#step-4), in 32-bit and 64-bit, with movies played by FFmpeg | **Done** (2026-12-31). See [4a, OpenAL Soft](#step-4a), [4b, building FFmpeg](#step-4b), [4c, playing the movies](#step-4c), and [4d, removing DirectSound](#step-4d) |
| 5 | [Vulkan renderer](PORT_PLAN.md#step-5) | In progress. Done: [5a, pictures to compare](#step-5a), [5b, Direct3D out of the shared code](PORT_PLAN.md#step-5b): [mesh structs](#step-5b-1), [names and calls](#step-5b-2), and [the build](#step-5b-3), [5c, the window](#step-5c), [5d, the Vulkan device](PORT_PLAN.md#step-5d): [a second program](#step-5d-1), [the device and the frame](#step-5d-2), [memory and uploads](#step-5d-3), and [the switch](#step-5d-4). And [5e](PORT_PLAN.md#step-5e): [shapes without textures](#step-5e-1), [textures](#step-5e-2), and [text and glows](#step-5e-3) |

<a id="step-1-cmake"></a>

### Step 1: what was checked (2026-12-31)

The reference was the Visual Studio 2022 projects inherited from metal-arms-pc,
built with the 2026 toolset (v145) because Visual Studio 2022 on this machine has
no MFC. They needed no source changes. Those projects and their scripts (`msvc/`,
`port/projgen/`, `port/gen_shaders.ps1`, `port/shasm/validate_shaders.ps1`) have
since been removed; they are in git history up to commit `ab9e197`.

- **Builds:** Debug and Release, 0 errors, from a tree with no generated files in
  it. About 12,700 warnings each, the same as the old projects.
- **Same settings:** the compiler, linker and resource options were compared.
  What differs only restates compiler defaults, apart from `_DEBUG` now also
  reaching the resource compiler, which sets the debug flag in the Debug exe's
  version info.
- **Same code:** built from the same source folder, all but 4 of 842 object files
  (421 per configuration) match the old projects' in code and data. `WinPrintf`
  (Debug) differs by its file name's case. `PauseScreen` (Release), `bot` and
  `Fworld` (Debug) differ because the compiler's output for them changes with
  the paths it is given: compiling `PauseScreen.cpp` twice with the same options
  but another output file name is enough.
- **Same shaders:** all 123 match the old script's, and all pass the validator.
- **Runs:** old and new, Debug and Release, each booted into mines 1 for 12 to 25
  seconds, with the maintainer playing a little in each. The level draws the
  same way, the logs match apart from timings and streaming waits, and there was
  no crash log.
- **Play test:** the maintainer played the CMake build and reported that it went
  well.

<a id="step-2a"></a>

### Step 2a: what was checked (2026-12-31)

`ma_win.exe` compiles and links for x64, in Debug and Release, with 0 errors.
**The 64-bit exe was not started in this step.** It was expected to crash, because the
data loaders and scripts still assumed 4-byte pointers.

What changed, apart from the maths:

| What | Change |
|---|---|
| CPU detection | Rewritten in Canine, using the compiler's CPUID intrinsic |
| Timer | The two `rdtsc` assembly blocks are now an intrinsic. The code that calls them is still switched off |
| `new` in every engine class | Takes `size_t`. The Debug check on `delete[]` no longer cuts pointers to 32 bits |
| Window and MFC calls | Pointer-sized versions of the same calls and handlers |
| Crash logger | Walks 64-bit stacks as well |
| Movies | The 64-bit build played none until [4c](#step-4c), because Bink is 32-bit only |
| Screenshots | The 64-bit build saved TGA until [Intel JPEG was replaced](#screenshots), because that is 32-bit only |
| Sound | The 64-bit build had no OpenAL Soft DLL, so it used DirectSound until [4a](#step-4a) |

- **The 32-bit build is unchanged where it should be.** Its object files were
  compared with ones built from commit `8533617`. In Release only `gameloop` and
  `ScreenGrab` have different code; in Debug also `fdx8timer`. `fcpu` replaces
  `fdx8cpu`. Six other Release files, and more in Debug, only place their global
  variables in a different order.
- **Crash logger:** tried in a small program of its own, as 32-bit and x64, with
  a bad write and a call through a NULL pointer. All four stacks were right.
- **CPU detection:** the same way. Both name the CPU and report its rated speed.
- **In the game:** not run as part of this step. Since then the 32-bit build has run
  mines 1 with it, during step 2b.

For 2b, the x64 compiler points at about 1,230 lines in 124 files that squeeze a
pointer through 32 bits (warnings C4311 and C4312). `MAScriptTypes.cpp` alone has
249, from the [script natives](#step-3c). It does
**not** warn about structs read straight from disc, which is the bigger problem.

<a id="step-2b-1"></a>

### Step 2b, piece 1: textures and fonts (2026-12-31)

With this, the 64-bit Release exe starts, opens the master file, sets up Direct3D
and creates the built-in font. It then crashed loading the first game data table,
which is [piece 2](#step-2b-2).

| What | Change |
|---|---|
| 2 GB limit | The 64-bit `ma_win` is linked with `/LARGEADDRESSAWARE:NO` and `/HIGHENTROPYVA:NO`, so that cut pointers still worked. [Lifted in 3d](#step-3d) |
| File reader | `disc/fdisc_view.h` in Canine: looks up data in a loaded file, and returns NULL if it's outside the file or misaligned |
| Textures | The header is described in `disc/fdisc_tex.h`. `ftex_ReadTexture` fills `FTexInfo_t` from it, for texture files and for the built-in font's texture |
| Fonts | The file is described in `disc/fdisc_font.h`. `ftext.cpp` fills the font struct from it and points at the letter arrays in the file, which hold no pointers. The struct is now separate from the file, so each font takes 604 bytes more in the 32-bit build |
| Damaged files | A texture or font that is cut short or refers to something it doesn't have now fails to load, instead of being read past its end |

- **Every retail texture and font:** all 4,009 textures and 6 fonts in the master
  file were loaded the old way and the new way in a 32-bit test program. Every
  field, image position and letter is the same, and so is the built-in font. The
  new code gives identical values as x64.
- **Damaged input:** 36,081 textures cut short and 24,100 fonts cut short were all
  rejected. 200,180 more with random bytes changed were rejected or read without
  going outside the file. `ftext_Load` gave its memory back after every kind of
  failure tried, including running out of it.
- **32-bit game:** Debug and Release each ran mines 1 for 25 to 40 seconds with no
  crash log, and textures and the HUD look right. The main menu does too,
  and the level picker is the same as in a build from before this change.
- **Builds:** all four, 0 errors, no warnings from the new files.
- **Not checked:** the pause menu, and any level other than the one above.

<a id="step-2b-2"></a>

### Step 2b, piece 2: game data tables (2026-12-31)

The 64-bit exe, Release and Debug, loads its first game data tables with
this. Both then crashed loading the first mesh, which is [piece 3a](#step-2b-3a).

| What | Change |
|---|---|
| Startup check | `ffile.cpp` no longer refuses 8-byte pointers. File handles are only indexes, so nothing there depended on it |
| Game data | The layout is described in `disc/fdisc_gamedata.h`. A file is checked once and then read where it is, without changing its offsets into pointers. The same goes for the game data inside world files |
| Handles | File and table handles are as wide as a pointer |
| Gaps between fields | Before a field that stores a pointer, `fgamedata.cpp` moves on to the next address a pointer can sit on. The new flag `FGAMEDATA_FLAGS_STRUCT_END` marks the end of a struct inside the struct, where the compiler can leave a gap too. Neither does anything in 32-bit. A new table needs that flag, and `sizeof` of the real type for each pointer |
| Tables that didn't fit in 64-bit | Pointer sizes written as 4 bytes: `edetpackdrop.cpp`, `collectable.cpp` and `weapon_laser.cpp`, whose raw 4-byte slots are now a struct. A struct inside a struct: `eproj.h` (Corrosive's rockets) and `botpart.cpp` |
| Field counts | `MG_HoldYourGround.cpp` and `BotTalkCsvFlags.h` divided a struct's size by 4 to count its fields. The counts are now written out, and checked in the 32-bit build |
| Damaged files | Game data that is cut short or refers to something it doesn't have now fails to load. Data inside a world file is checked against the size it gives for itself |

- **Every retail table:** all 915 `.csv` files (4,959 tables) and all 11,555 blocks
  of game data in the 58 world files (58,947 tables) were read with the old and the
  new code in a 32-bit test program. Every table, field, text and lookup is the same.
  The new code gives identical results as x64.
- **Filling structs:** each retail table was also read through the game's field
  descriptions that have the same number of fields. In 32-bit the old and new code
  gave the same result and the same bytes every time. As x64 the values are the same
  and land in the right places.
- **All 90 field descriptions against their structs:** 89 were compared with the
  layouts in the compiler's debug information, 32-bit and x64, Debug and Release. The
  other, for footstep sounds, was read by hand. All fit.
- **Damaged input:** 248,460 files cut short were all rejected. 101,120 with random
  changes were rejected or read without going outside the file.
- **32-bit game:** Debug and Release each ran mines 1 for 40 to 60 seconds with no
  crash log. The level and HUD look right, and the log is the same as before apart
  from timings. One of the three Debug screenshots came out black; the next, taken at
  the same point, was fine.
- **Builds:** all four, 0 errors, no warnings from the new files.
- **Not checked:** firing the laser, collectables, detpacks, Corrosive, bots falling
  apart and Hold Your Ground in the game.

<a id="step-2b-3a"></a>

### Step 2b, piece 3a: meshes and collision (2026-12-31)

The 64-bit exe, Release and Debug, now loads its first nine meshes. **It still
doesn't reach a menu.** Both crash in `_ResLoadCreate` (`fsndfx.cpp:540`), loading
the first bank of sound effects, whose file is still used as if it were the 64-bit
struct. That is part of piece 6.

| What | Change |
|---|---|
| Meshes | The layout is described in `disc/fdisc_mesh.h`. Canine's `mesh/fmeshload.cpp` checks a file as a whole and builds a separate mesh from it, instead of turning a copy of the file into one. Meshes inside world files load the same way |
| `fdx8load.cpp` | Now split: it calls Canine, and still does the shader registers, textures and Direct3D buffers itself. That part is Fang2's code, so moving it means rewriting it. [Piece 3b](#step-2b-3b) did that for the registers and textures. A TODO in `fmeshload.cpp` lists what is left |
| Fang2 headers | 27 unnamed structs in `fdata.h`, `fversion.h`, `fgamedata.h` and `fGCdata.h` got the name of their typedef, and `fcolor.h` a clearer cast. C++23 doesn't compile them otherwise, and Canine now includes them |
| Shader registers | What they refer to, texture instances and motifs, is now built from the file too, and shared between registers like before. The registers were still 32 bits wide and held cut pointers, until [piece 3b](#step-2b-3b) |
| Material hash | It covers a struct with a pointer in it. `fRenderSort.cpp` now hashes that pointer as 4 bytes, so the hash is the same in 32-bit and x64 |
| Damaged files | A damaged mesh fails to load. A load that fails halfway now also releases the D3D buffers it made |
| Collision code | No changes. Nothing in it depends on the size of a pointer, apart from the cut pointers of piece 8 |

- **Every retail mesh:** all 1,289 `.ape` files and the 1,691 meshes in world files
  were loaded with the old and the new code in a 32-bit test program, with D3D and
  textures faked. Everything in the loaded mesh is the same, including the buffers,
  collision trees, registers, what they share, texture order and hashes. The new code
  gives identical results as x64.
- **Collision:** 234,204 ray, sphere, capsule and hull tests against those meshes,
  through the engine's own functions, gave the same 3.2 million impacts, bit for bit,
  with the old code, the new code and as x64.
- **Damaged input:** 261,276 files cut short were all rejected. 40,684 with random
  changes were rejected or loaded without going outside the file, and what loaded
  could be used for collision. After 1,936 forced failures of an allocation or a D3D
  call, nothing was left behind.
- **Memory:** in 32-bit all retail meshes together take 1.8% less than before. 19 take
  more, by 2.3% at most. As x64 they take 5% more than in 32-bit.
- **32-bit game:** Debug and Release each ran mines 1 for 50 seconds with no crash
  log. The level and HUD look right, and the log is the same as before apart from
  timings and a few small memory sizes.
- **Builds:** all four, 0 errors, no warnings from the new files.
- **Not checked:** any level other than mines 1, collision between very flat hulls
  (left out of the test because of the last bug below), and drawing a mesh in the 64-bit game.

Three bugs in the old code came up and are **not fixed**:

- **`fdx8sh.cpp` reads one register too many** for `FSHADERS_ADD_BASE`, `ADD_vBASE`
  and three liquid shaders. In a mesh file the material's light registers come next,
  and the first of them is 0 in every retail mesh that does this. The new loader keeps
  that order, because the game crashes without it.
- **`fcoll_kDOP.cpp` can write past the end of the impact buffer** outside production
  builds: once it is full, the loop counts the overflow and carries on.
- **`_IntersectDynamickDOPAndTriangle`** (`fcoll_kDOP.cpp`) has room for 16 contact
  points, but a very flat hull can have up to 24.

<a id="step-2b-6"></a>

### Step 2b, piece 6: sounds and particles (2026-12-31)

The 64-bit exe, Release and Debug, now loads everything it needs before the level,
and starts on the level itself. **It still doesn't reach gameplay.** Both crash in
`fvis_FixupPortalData` (`fvis.cpp:3363`), where the world's visibility data is still
used as if it were the 64-bit structs. That is part of piece 5, so that one is next.

| What | Change |
|---|---|
| Sound effect banks (`.sfb`) | Canine's `sound/fsndfxload.cpp` checks the file and builds the bank. `fsndfx.cpp` still loads the wave bank for it and looks up the waves |
| Particles (`.fpr`) | Canine's `particle/fparticleload.cpp` checks the file and builds the definition. `fparticle.cpp` still loads the texture and looks up the sound. In x64 every particle file was refused before, because of its size |
| Wave banks (`.wvb`) | `fdx8audio.cpp` already built a separate bank, with the sound decoded. It now reads the file through Canine's `disc/fdisc_sound.h`, which checks it first |
| Memory | The first two files are now released after loading, like meshes, because the structs are no longer in them |
| Fang2 headers | `FParticleKeyFrame_t`, `FParticleDef_t` and `FVisAABB_t` got a name, for C++23 |

- **Every retail file:** all 95 effect banks, 235 particles and 95 wave banks were
  loaded with the old and the new code in a 32-bit test program. The results are the
  same, including every decoded sound sample. The new code gives identical results as x64.
- **Damaged input:** 278,672 files cut short or with random changes were rejected or
  loaded without going outside the file. Every one that was cut short was rejected.
  After 425 forced failures of an allocation, nothing was left behind.
- **32-bit game:** Release and Debug each ran mines 1 for 20 seconds or more with no crash
  log, and the picture looks right.
- **64-bit log:** up to the crash it is the same as in 32-bit, apart from memory sizes and
  the two libraries that build doesn't have (OpenAL Soft and the movie player).
- **Builds:** all four, 0 errors, no warnings from the new files.
- **Not checked:** how anything sounds, and sounds or particles playing in the 64-bit game.

Left for piece 8: bank and wave handles are pointers cut to 32 bits, and the heap in
`fheap.cpp` aligns to only 4 bytes by default, also in x64. x86 processors allow that,
and the new loaders ask for 8.

<a id="step-2b-5"></a>

### Step 2b, piece 5: levels (2026-12-31)

The 64-bit exe, Release and Debug, now loads mines 1 itself: the visibility data, the
meshes and the list of objects. Then it starts to create the objects. **It still doesn't
reach gameplay.** Both stop at the first enemy's animations. Debug fails an assertion in
`_ResLoadCreate` (`fanim.cpp:184`), which uses the file as if it were the 64-bit structs.
Release crashes just after that. This is [piece 4](#step-2b-4).

| What | Change |
|---|---|
| Visibility data | Canine's `world/fworldload.cpp` checks it and builds the `FVisData_t` in memory of its own. `fvis.cpp` still sets up the lights, the lists and the portals' flags |
| Objects | The same file checks the list and builds the array of `CFWorldShapeInit`. Names, points, colours and game data stay in the file's memory, which is released after the objects are made, as before |
| Level meshes | `fresload.cpp` kept the meshes' offsets and their pointers in one array. Now there are two |
| Damaged levels | A failed seek or a file that's too short used to count as read. Now the level fails to load. The error path for meshes also no longer frees memory with the wrong function |

- **Every retail level:** the visibility data and objects of all 58 `.wld` files were loaded
  with the old and the new code in a 32-bit test program, with the same result. The new
  code gives identical results as x64. All 11,555 pieces of game data in them are found
  and accepted.
- **Damaged input:** 484,300 blocks cut short or with random changes were rejected or loaded
  without going outside them. Most files end in padding, and only cuts in there were
  accepted. After 678 forced failures of an allocation, the load failed as it should.
- **Damaged levels in the game:** the 32-bit Release game was started on mines 1 with four
  kinds of damage. Each time the level failed to load and the game quit without a crash.
  One of them, a block size larger than the file, leaves no message in the log.
- **32-bit game:** Release and Debug each ran mines 1 for 20 seconds or more with no crash
  log, and the picture looks right.
- **64-bit log:** the same as in 32-bit up to the animations, apart from memory sizes, paths
  and the two missing libraries.
- **Builds:** all four, 0 errors, no warnings from the new files.
- **Not checked:** visibility, portals and collisions while playing the 64-bit game. Of the
  levels, only mines 1 was run in the game.

<a id="step-2b-4"></a>

### Step 2b, piece 4: animations (2026-12-31)

**The 64-bit Release exe now reaches gameplay.** It loads mines 1, and for the 45 seconds
it ran it looked like the 32-bit build. The AI's path data is still wrong in it, though.
The path file is used as if it were the 64-bit `CAIGraph`, which is larger than the 32-bit
one. Release reads the wrong bytes without noticing. Debug stops at an assertion in
`CGraphSearcher::ResolveHazardPtrs` (`AiGraphSearcher.cpp:419`) when the level starts to
play. This is [piece 7](#step-2b-7).

| What | Change |
|---|---|
| Animations of bones (`.mtx`) | Canine's `anim/fanimload.cpp` checks the file and builds the `FAnim_t`. `fanim.cpp` only names it after its file, as before |
| Animations of the camera (`.cam`) | The same file builds the `FCamAnim_t` |
| Memory | Both kinds of files are now released after loading, like meshes, because the structs are no longer in them |
| Fang2 headers | Structs in `fanim.h` and `fcamanim.h` that have functions got a name, for C++23 |

- **Every retail file:** all 588 `.mtx` and 20 `.cam` files were loaded with the old and the
  new code in a 32-bit test program, with the same result. The engine's own code then played
  each one at 30 moments, and every frame was the same. The new code gives identical
  results as x64, in the data and in the frames.
- **Damaged input:** 365,560 files cut short or with random changes were rejected, or loaded
  and played, without a crash. The only cuts that were accepted are in the last 3 bytes, which are
  padding. After 608 forced failures of an allocation, the load failed as it should.
- **32-bit game:** Release and Debug each ran mines 1 for 45 seconds or more with no crash
  log, and the picture looks right.
- **64-bit log:** the same as in 32-bit for Release, apart from numbers and the two missing
  libraries.
- **Builds:** all four, 0 errors, no warnings from the new files.
- **Not checked:** playing the 64-bit game by hand, a camera animation in the game, and any
  level other than mines 1.

<a id="step-2b-7"></a>

### Step 2b, piece 7: AI path data (2026-12-31)

**The 64-bit exe, Release and Debug, now runs mines 1 with the right path data.** Ten other
levels also load and run in 64-bit Release. This was the last piece that fixes how a file is
loaded. What's left of 2b is pointers cut to 32 bits (piece 8) and the shader registers (3b),
which both still work because of the [2 GB limit](#step-3d).

| What | Change |
|---|---|
| Path files (`.gt`) | Canine's `disc/fdisc_aigraph.h` describes the file and checks it. The game's `CAIGraph` used to be the file itself. Now it's an object of its own (`CAIGraph::UseFile`), and only the points, connections and names stay in the file's memory |
| Damaged path files | The level still loads, without pathfinding, as before. The check now also covers the connections, not only the size of the file |
| A pointer half cleared | The `CAIGraph` constructor set a `BOOL` that shares its memory with a pointer, which in 64-bit left half of the pointer as it was |
| An old bug | `CAIGraphDataAccess::InitEdgeToPoiLookup` skipped 6 connections for each unused point. There are 5 since metal-arms-pc changed that to match retail. The table it fills in was wrong, and in one retail level it was written past its end, by 27 entries. Nothing uses the table yet |

- **Every retail file:** all 55 `.gt` files were loaded with the old and the new code in a
  32-bit test program, with the same result, also from the game's own functions that look up
  points and connections. The new code gives identical results as x64.
- **Damaged input:** 151,250 files cut short or with random changes were rejected or used
  without going outside the file. Every one that was cut short was rejected. After 11 forced
  failures of an allocation, the graph stayed empty, as it should.
- **Mines 1:** all four builds ran it for 28 seconds or more with no crash log, and the
  64-bit pictures look right. The 32-bit and 64-bit logs are the same, apart from numbers and the two
  missing libraries.
- **Other levels:** `wedmmines02`, `wewccomm_01`, `weshhangr01`, `wewzzombi01`, `wewhchase01`,
  `wessstatn02`, `wemccity_01`, `we01multi01`, `wesccorros1` and `werrreactr1` each ran for 20
  seconds in Release, in 64-bit and in 32-bit. None crashed, and the logs match in the same way.
  In one 64-bit run of `weshhangr01` an enemy attacked, which adds a line. Three more runs
  didn't have it.
- **Script error in `wewhchase01`:** "Can't load Yellow RAT mesh on this level" shows in 32-bit
  as well. The test starts a level by its file name, as a generic level, so the game doesn't
  know that it's the one with yellow RATs. Gone since [3b](#step-3b).
- **Builds:** all four, 0 errors, no warnings from the new files.
- **Not checked:** playing the 64-bit game by hand, how enemies find their way over a longer
  time, and the other 47 levels.

<a id="step-2b-3b"></a>

### Step 2b, piece 3b: shader registers (2026-12-31)

**No shader register holds a cut pointer any more.** A register is a number, a colour or a
texture that a material passes to its shader, and it was 32 bits wide whatever it held. That
only worked in 64-bit because of the [2 GB limit](#step-3d).

| What | Change |
|---|---|
| Registers | `fshaders.h` has a new type, `FShRegister_t`, as wide as a pointer. `fsh.h`, `fmesh.h`, `Fmesh.cpp`, `dx/fdx8sh.cpp` and `dx/fdx8mesh.cpp` use it. In 32-bit it's the same as the `u32` before |
| Loading them | New in Canine: `mesh/fmeshreg.cpp`. It checks the registers in the file, loads the textures, including those that flip between pages, and makes the material's hash. The old code for that is gone from `fshaders.cpp`, `fRenderSort.cpp` and `dx/fdx8load.cpp` |
| `fshaders.cpp` | Back to the original's tables, without the code that piece 3a added |
| `dx/fdx8load.cpp` | What's left for later: the Direct3D buffers, and the vertices for collisions |
| A list one register too short | `CFMeshInst::SetLightmaps` added 1 byte to the size instead of 1 register. In 32-bit, rounding up hid that. With wider registers it would have written past the end |
| End of the lightmaps | `dx/fdx8sh.cpp` took any pointer from `0xffffffff` up for the end marker, which would have dropped lightmaps above 4 GB. It now only compares with the marker itself |
| Page numbers of 10 and up | For a flip texture that starts at such a page, the old code added the two digits instead of reading the number. Retail's all start at 00 or 01 |
| Out of memory | A mesh now fails to load if there's no memory for the pages of a flip texture. It used to load without them |

- **Every retail mesh:** all 2,980 were loaded with the old and the new code in the 32-bit
  test program of [piece 3a](#step-2b-3a), with the same registers, shared textures, hashes,
  order of loading and 3.2 million collision impacts. The new code gives identical results as
  x64. The same holds with a level's own reflection texture, and with lights added to
  17,845 lightmaps, which retail's meshes don't have.
- **Above 4 GB:** the x64 test also ran without the 2 GB limit, with every mesh, texture and
  the program itself above 4 GB. All 2,980 meshes load with the same result.
- **Damaged input:** 301,960 files cut short or with random changes caused no crashes. Every
  one that was cut short was rejected. After 1,951 forced failures of an allocation or a D3D
  call, nothing was left behind.
- **Compiler:** the x64 build has no warning about a cut pointer left for a register.
- **Memory:** in 32-bit the same as before. As x64, all retail meshes together take 7% more
  than in 32-bit, where it was 5%.
- **Mines 1:** all four builds ran it for 20 seconds or more with no crash log.
- **Other levels:** `wewccomm_02`, `wessstatn02`, `wemccity_03`, `we15multi15`,
  `wewhchase01`, `weshhangr01`, `wewzzombi01` and `werrreactr1` ran for 15 seconds each in
  64-bit Release, and the first four also in 32-bit. Those have the most objects with their
  own lightmaps. None crashed. The 32-bit and 64-bit logs are the same, apart from numbers and
  the two missing libraries. On screen the runs looked right.
- **Builds:** all four, 0 errors, no warnings from the new files.
- **Not checked:** drawing with registers above 4 GB, which [piece 8](#step-2b-8) did on
  mines 1. Comparing pictures across many levels waits until the Vulkan renderer.

Not fixed: an object's own lightmaps can have lights too, and `SetLightmaps` stores the
number of one where `fdx8sh.cpp` expects a pointer. All 427 such objects in retail have one
lightmap without a light.

<a id="step-2b-8"></a>

### Step 2b, piece 8: cut pointers (2026-12-31)

**Outside the scripts, no pointer is known to be cut to 32 bits any more.** This is the last
piece of 2b. The [2 GB limit](#step-3d) stays on until the end of step 3,
because scripts still hold game objects in 32-bit cells.

| What | Change |
|---|---|
| Casts | Pointers that went through `u32` or `s32` go through `uintptr_t`, in the engine and the game. `uintptr_t` comes from `<stddef.h>`, which `fangtypes.h` now includes |
| Handles | Handles that are really pointers are `uintptr_t`: sound banks and waves, text areas, cutscenes and muzzle flash groups. `faudio_IsValidBankHandle` and `faudio_IsValidWaveHandle` also compared only half of one |
| Heap | `fheap.cpp` and `fres.cpp` keep addresses as `uintptr_t`. Memory is aligned to the size of a pointer by default, which was always 4 bytes |
| Alignment macros | `FMATH_BYTE_ALIGN_UP` and `_DOWN` cleared the top half of an address when the alignment was a 32-bit variable |
| Checkpoints | 52 lines saved or loaded a pointer with `SaveData( (u32 &)m_pThing )`, which keeps half of it. They use the new `SavePointer` and `LoadPointer` in `FCheckPoint.h` |
| AI memory | Seven pointers that AI jobs and reactions store were packed as 32-bit numbers, and read back into half a pointer. They use the new `PokePtr` and `PeekPtr` in `AIKnowledge.h` |
| Coliseum | Its list of enemies was cleared with 4 bytes per pointer, so half the list kept old values |
| Events | The three values of an event are `uintptr_t`. They are only cut when a script receives them |
| Sound banks | `dx/fdx8audio.cpp` fills each wave field by field, because a handle in memory is now wider than in the file |

The compiler doesn't warn about the checkpoint, AI and Coliseum bugs. They were found by
searching for reference casts, casts to `u32 *` and sizes counted in fours.

- **Compiler:** a full 64-bit rebuild had 2,011 places with a warning about pointer size
  before. Now only the script files have any: `MAScriptTypes.cpp`, `FScriptTypes.cpp`,
  `Actor.cpp`, `FScriptInst.cpp` and `amx.c`. Those wait for [step 3](PORT_PLAN.md#pawn).
- **Above 4 GB:** a test copy of the 64-bit game without the limit ran mines 1 with all its
  memory above 4 GB. It looked the same and wrote the same log.
- **Checkpoints:** that copy also saved and restored on a timer, two restores of the start of
  the level and two of a later save. Nothing crashed in Release, and no assertion failed
  in Debug.
- **Mines 1:** all four builds ran it with no crash log, and it looked right.
- **Builds:** all four, 0 errors.
- **Not checked:** other levels, which includes the Coliseum, the cutscene script calls, and
  fighting, dying or driving above 4 GB. Running mines 1 there doesn't mean the scripts are
  safe: an object that a script passes on is still cut.

Checkpoints are a little larger in 64-bit: 188,864 bytes for mines 1, where 32-bit takes
177,024. There is room for 311,296, and larger levels haven't been measured.

<a id="step-3a"></a>

### Step 3a: converted scripts (2026-12-31)

**The build converts all 200 retail scripts to ones that Pawn 4.2 runs.** The game uses them
since [3b](#step-3b).

| Where | What |
|---|---|
| `Lib/Canine/script/fscriptconv*` | The converter. It works in memory only, so the game can call it later |
| `Lib/Canine/disc/fdisc_script*` | The layout of retail's scripts, and unpacking them |
| `port/scriptconv/` | The tool around it. Takes the scripts out of the master file and writes `data\scripts\*.amx` beside the exe |

What the converter does:

- Gives the instructions their new numbers. It knows the 55 that retail uses and refuses
  others. `MOVE.alt` has no match and becomes a push and a pop.
- Makes jumps, calls and case tables relative, and puts a `HALT` at address 0, where Pawn
  returns to when a script function ends.
- Moves the line numbers from the code to the debug table that Pawn's own compiler writes.
  Script errors show them.
- Unpacks the code, and builds Pawn's header and table of names.

`STACK` leaves a different value in a register than it used to, but no retail script reads it.

Both VMs were put in a test program with stand-ins for the game's functions, which return
random values and change script variables:

- **Every instruction:** a separate script compared all 90,591 instructions, 4,578 jumps and
  calls, 645 case targets and 14,379 line numbers with the originals, by the names in both
  VMs' source. All match.
- **Both VMs, 32-bit:** over 370,000 runs of script functions with 2.7 million native calls.
  Calls, arguments, results, script variables, stack and line numbers were the same. The one
  difference is negative data addresses, which only Pawn refuses. They came from
  random values: with small ones, in 72,000 runs, there were none.
- **64-bit Pawn with 32-bit cells:** does the same as 32-bit Pawn.
- **Coverage:** random values reach 57% of the scripts' lines. They reach every
  instruction but five, and those ran on both VMs in a small handmade script.
- **Damaged scripts:** 1.8 million, with the address sanitizer, 32-bit and 64-bit. The
  converter never touched memory it shouldn't. Pawn's loader refused the 1% it let through
  that were still wrong.
- **Builds:** all four, 0 errors. The 32-bit and 64-bit tools write the same files. A build
  without changes doesn't convert again.
- **In the game:** see [3b](#step-3b).

<a id="step-3b"></a>

### Step 3b: scripts on Pawn (2026-12-31)

**The game runs retail's scripts on Pawn 4.2, in 32-bit and 64-bit.** SmallAMX is
gone from the repository.

| Where | What |
|---|---|
| `port/pawn/` | Builds Pawn's `amx.c` from `dep_src`, unmodified, with 32-bit cells |
| `Lib/Canine/script/fscriptvm*` | Ours around it: loads a converted script, calls its functions, turns addresses into pointers, finds line numbers |
| `FScript*`, `FNativeUtil*` in Fang2 | Use that. The classes are otherwise the same |
| All natives | Their parameters are now `const cell *`, because Pawn's are read-only. Only `Bot_GotoE` wrote to one |

What is different from before:

- The game needs `data\scripts\` beside the exe. If a script isn't there or is damaged, the log says
  so and the level runs without it.
- A script that the VM stops is in the log now, with the line and the reason. It used to be
  only "Error executing".
- Pawn doesn't start a script if any of its natives is missing, so those get a stand-in that logs the
  call and returns 0.
- A string longer than the buffer of a native is cut off. It used to be written past the end.
- SmallAMX's own functions, such as `strlen` and `printf`, are gone. No retail script uses them.

**A hole in the earlier tests:** starting a level with `SKIP LEVEL SELECT=1` used the tables of a
placeholder level, which has no scripts. The automatic runs of mines 1 in steps 1 to 3a were
started that way, so no script ran in them. Scripts only ran when somebody started a level
from the menu. Now this setting looks up which level the world file in `LAST FILE` belongs to, and
loads that one as the menu does, but without its intro movie. Only a world that no level uses still
gets the placeholder, and the log says so.

- **Mines 1, old VM and Pawn, 32-bit Release:** the same 14 scripts load, and the logs are the
  same apart from times and folders. So is the size of a checkpoint, which includes the variables of
  all scripts. The picture is the same.
- **Mines 1 with Pawn, all four builds:** no crash, no script stopped. Started with
  `SKIP LEVEL SELECT=1`, all 14 scripts load.
- **Play test:** the maintainer played mines 1 in 32-bit and 64-bit, along the same route, with test
  copies that noted each script line that calls the game. Both made the same calls in the same
  order. Walking into the tripwire `buddygo1` started the music, moved a door and sent the
  robots off, as `xedm_budgo1.sma` says.
- **The new code alone,** 32-bit and 64-bit, with the address sanitizer: 48,000 runs of functions
  from all 200 scripts did the same as calling Pawn directly. That covers arguments, addresses,
  line numbers and recovery after an error.
- **Broken input:** missing natives, missing scripts, files cut short and 1,500 damaged headers. All
  are refused or harmless.

<a id="step-3c"></a>

### Step 3c: handles instead of pointers (2026-12-31)

**Scripts no longer see pointers.** Their variables are 32-bit, so a 64-bit pointer didn't fit, and
the game only worked because of [the 2 GB limit](#step-3d). Now scripts get a
handle for each object, in 32-bit as well.

| Where | What |
|---|---|
| `Lib/Canine/script/fscripthandle*` | The table of objects, and `FScriptEventData` for the values of an event |
| Natives | `fscripthandle_Get<CBot>(aParams[1])` instead of a cast, and `fscripthandle_Make(pBot)` to return an object |
| `CFScriptSystem::TriggerEvent` | Takes pointers and numbers as they are. Passing a pointer that was cast to a number doesn't compile in 64-bit |
| Listeners in C++ | Get real pointers, as before |

- **The same object always has the same handle** until the next level loads. So scripts can compare
  handles, and the ones in a checkpoint still work after it is restored.
- **A handle is as good as the pointer was, no better:** it doesn't notice when its object is deleted.
- **Anything that isn't a handle gives NULL** and a line in the log. It used to be a wild pointer.
- **Movie handles** were cut as well, without a warning from the compiler. They are pointers with the
  type of a number.
- **The compiler guards this now:** C4302, C4311 and C4312 are errors. The 64-bit build had 378 of
  them before.

- **All 200 retail scripts alone,** once with pointers as before and once with handles, 32-bit and
  64-bit with the address sanitizer: 200,000 function runs in each, no difference. The same test
  found no object that ends up in a native that doesn't expect a handle.
- **Mines 1, against the version before, 32-bit and 64-bit:** test copies noted what each script
  calls and with which objects, and sent the scripts tripwire, switch, action, possess and
  destruct events. Old and new made the same calls: 1,913 different ones in 32-bit, 1,813 in a
  shorter 64-bit run. They also did after restoring a checkpoint halfway.
- **The table** held 318 objects in that run. It has room for 4,096, and the log says if it is full.
- **Not checked:** movie handles in the game, and other levels.

<a id="step-3d"></a>

### Step 3d: the 2 GB limit is gone (2026-12-31)

**The 64-bit game no longer depends on its memory being below 2 GB.** Since
[the start of 2b](#step-2b-1) it was linked with `/LARGEADDRESSAWARE:NO`, which kept all memory
where a pointer cut to 32 bits still works. That hid mistakes, so it was only there until the
last known cut pointers were gone. Now `App/ma/CMakeLists.txt` sets nothing, and Windows puts
the game above 4 GB. A cut pointer that is still left will crash when it is used.

Only the link options changed. The 32-bit build is the same as before.

- **Search:** the compiler stops at a cast that cuts a pointer, but not if it goes through
  `uintptr_t` first. All of those were looked at, along with casts of handles and of references.
  What is left are distances, indexes and numbers. Some log messages print half an address.
- **Memory:** while mines 1 ran, Release and Debug had nothing of their own below 4 GB.
- **Mines 1, with and without the limit:** a test copy sent the scripts events, killed all 16
  robots, restored a checkpoint, sent the events again and killed the player. Both made the same
  1,125 different script calls and wrote the same log. No crash.
- **Mines 1, normal exes:** 64-bit Release and Debug run it with all 14 scripts. The Release log and
  the checkpoint size are the same as before. All four builds have 0 errors.
- **Not checked:** other levels, driving, the Coliseum, movies started by scripts, and a long play
  session. If the 64-bit build crashes somewhere and the 32-bit one doesn't, suspect a cut pointer.

<a id="step-4a"></a>

### Step 4a: our own OpenAL Soft (2026-12-31)

**Both builds play sound through an OpenAL Soft that we build ourselves.** For the 64-bit build it is
the first time that it uses OpenAL at all. The ready-made 32-bit DLL is gone from the repository.

| Where | What |
|---|---|
| `port/openal/build.cmake` | Builds OpenAL Soft from the unmodified source in `dep_src`. Run once. The [README](../port/openal/README.md) has the details |
| `shared_libs/x86`, `shared_libs/x64` | Where it installs the headers, the library and the DLL |
| `CMakeLists.txt` | Finds it with `find_package(OpenAL)`. `shared_libs` is added to the normal search path, after `CMAKE_PREFIX_PATH` |
| The old headers in `port/openal/` | Gone. They were the same as the ones in `dep_src` |

It is built with the older v143 compiler, because 1.25.2 doesn't compile with v145. No code in the
game or the engine changed.

- **The DLLs alone:** a test program played the same scene through the old DLL and both new ones, with 24
  sounds that move, loop, change pitch, pause and stream. In stereo, headphones, 5.1 and 7.1, the 32-bit
  one gives exactly the same samples as the old one. The 64-bit one differs by at most 0.002 of
  a 16-bit step.
- **Same extensions and exported functions** in all three. The new ones need only Windows' own DLLs.
- **Speed:** up to 50% slower than the old one, which GCC compiled. That is still little: 10 seconds of
  the slowest mode, headphones, take under 0.4 seconds of one core.
- **Mines 1:** all four builds start OpenAL and run it with no crash.
- **The game's sound:** recorded to a file while test copies played the same events, with the old DLL
  and both new ones. Loudness, balance and pitch match second by second.
- **Listening:** the maintainer played mines 1 in 64-bit, and it sounds right.
- **The build:** finds our OpenAL for each width, and another one if `CMAKE_PREFIX_PATH` has it. Without
  any, or without the source or the toolset, it stops with a message that says what to do.
- **Not checked:** 5.1, 7.1 and headphones in the game.

<a id="step-4b"></a>

### Step 4b: our own FFmpeg (2026-12-31)

**FFmpeg decodes all 39 retail movies, and the result is nearly the same as Bink's, bit for bit.**
The game uses it since [4c](#step-4c).

| Where | What |
|---|---|
| `port/ffmpeg/build.cmake` | Builds avcodec, avformat and avutil from the unmodified source in `dep_src`, with only the Bink parts, and installs them in `shared_libs`. Run once. The [README](../port/ffmpeg/README.md) has the details |
| `cmake/FindFFmpeg.cmake` | Lets `find_package(FFmpeg)` find them, or another build in `CMAKE_PREFIX_PATH` |
| `port/ffmpeg/has_bink.c` | CMake runs it each time it configures, and stops if this FFmpeg has no Bink decoder |

A test program decoded every movie with our DLLs. The 32-bit one did the same with the original
`binkw32.dll`, and compared each frame and the sound:

- **Complete:** every movie gives the number of frames its header says, 56,733 in all, with no errors, and
  the frame times always go up. 32-bit and 64-bit FFmpeg give identical pictures.
- **Picture:** 19 movies are identical to Bink's. In the other 20, some frames have a few single
  pixels whose brightness is off by exactly 128: at most 12 in a frame of 307,200, and 3,290 in all
  movies together. In many of them, Bink's value fits the picture better. The cause isn't known.
- **Sound:** of 74 million points in time, 4,603 samples differ by more than the rounding. Those looked at
  are at loud peaks, where Bink seems to clip a bit earlier than FFmpeg does.
- **Rewinding** to the first frame works, which the loading screen needs.
- **Speed:** about half a millisecond for a frame, 3.6 at most.
- **Two more things 4c can rely on:** sound comes out as floating point, and the picture as YUV 4:2:0 in
  limited range.
- **Not checked here:** playing them. That is [4c](#step-4c).

<a id="step-4c"></a>

### Step 4c: movies played by FFmpeg (2026-12-31)

**Both builds play the movies with FFmpeg, and Bink is out of the build.** The player is a new Canine
module, and nothing that calls it changed.

| Where | What |
|---|---|
| `movie/fmovie2*` | The functions the game calls, and the timing |
| `movie/fmoviefile*` | Reads and decodes a file with FFmpeg, and converts the picture to RGB |
| `movie/fmoviesound*` | Plays the sound with OpenAL |
| `movie/fmoviedraw*` | Draws the picture with Direct3D 9. It goes when the [Vulkan renderer](PORT_PLAN.md#step-5) comes |

Old `dx/fdx8movie2.cpp` is kept, marked and unbuilt. `dx/fdx8movie2_none.cpp`, our stand-in for 64-bit, is
gone. Bink's files are still in the repository, but nothing uses them.

- **The game doesn't come with FFmpeg.** The player has to have it [installed](BUILD.md#ffmpeg). When the
  game starts, it looks for the three DLLs and the Bink decoder. If anything is missing, a message box
  and the log say what, and the game runs without movies. So that it can start at all then, the DLLs are
  loaded when they are first used.
- **Timing.** The position of the sound is the clock, and late frames are skipped. Movies without sound
  use the computer's clock.
- **Same volume and colours as Bink**, which were measured from `binkw32.dll`: a volume of 0.5 gives a
  gain of 0.315, and the colours are BT.601.

What was checked:

- **Timing, outside the game.** A test program played movies with the module's own code, and compared each
  picture with the sound's position. Over a whole movie of 26 seconds the picture was between 29 ms
  behind the sound and 5 ms ahead in both widths, which is within one frame, and no frame was skipped.
- **Stalls.** After the program stood still for 0.5 and for 4 seconds, picture and sound were in step
  again. Pausing, looping, movies without sound and playing without OpenAL work too.
- **Volume.** The sound of a logo movie at 0.25 was recorded, and is as loud as Bink's curve says.
- **In the game, Release in both widths:** the logo movies, the loading screen and the first level's intro
  movie. No frames were skipped, and there was no crash, also when the game was closed during a movie. The
  64-bit Debug build was run through the loading screen and the intro movie.
- **FFmpeg missing, and FFmpeg without the Bink decoder:** the 64-bit game shows the message, and then runs to
  the menu.
- **Found on the way, and not new:** a Debug build that is started with `play` stops at an assertion in
  `wpr_languageselect.cpp` (line 394). The build from before this change does the same.
- **Watched and listened to:** the maintainer followed the test runs, and the movies looked and sounded good.
- **Not checked:** the attract movie, movies started by scripts, and pausing in the game.
- **When OpenAL doesn't start,** movies are silent, like [the rest of the game](#step-4d).

<a id="step-4d"></a>

### Step 4d: no more DirectSound (2026-12-31)

**OpenAL is now the only way the game plays sound.** DirectSound is out of the code and the build.

| Where | What changed |
|---|---|
| `dx/fdx8audio.cpp` | The DirectSound half is gone. The OpenAL half is the same code as before |
| `fang.h`, `Settings`, `SoundDlg` | The `Classic` choice is gone. The other saved values mean what they did, and a saved `Classic` becomes `Automatic` |
| `level.cpp` | When music couldn't start, a value was written outside an array. Fixed |
| `MAScriptTypes.cpp` | Without sound, a script that asks for a sound no longer brings up the script error box, which stops play until Jump is pressed |

**When OpenAL doesn't start, the game runs without sound**, as it does with `INSTALL AUDIO=0`, and the log
says why. Mission messages don't work then: one with a streamed voice fades right after it appears, and
one with another sound doesn't show. That was read in the code, not seen in the game.

What was checked:

- **Same sound as before.** Test copies with the old and the new sound code played the same sequence in
  mines 1, recorded to a file: plain, panned, faster, positioned and moving sounds, pausing, and a music
  stream. In both widths, loudness left and right is the same at every step, within 0.4 dB. The moving
  sound differs most.
- **Without `soft_oal.dll`, 64-bit:** mines 1 in Release and Debug, and the logo movies, which play silently.
  In Release, a test copy also sent events to everything scripted, killed the 16 robots,
  restored a checkpoint and killed the player. No crash, and the game closes normally.
- **Without an output device, 32-bit Release:** mines 1 runs, and the log says so.
- **An old `Classic` setting** starts OpenAL as `Automatic`.
- **The exe** no longer loads `dsound.dll` or `msacm32.dll`, in both widths.
- **Listening:** the maintainer played mines 1 in 64-bit, and it sounds good.
- **Not checked:** headphones, 5.1 and 7.1, and other levels without sound.

<a id="step-5a"></a>

### Step 5a: pictures to compare (2026-12-31)

**Direct3D 9 draws the same pictures each time, to the last pixel.** That holds for 13 test scenes and for mines
1, and also between the 32-bit and the 64-bit build. So any difference that Vulkan shows later comes from Vulkan.

[BUILD.md](BUILD.md#comparing-pictures) says how to use the three tools:

| Tool | What it does |
|---|---|
| `port/rendertest` | Draws fixed scenes with the engine alone, without the game. Ten need no retail data. Four have retail text and meshes, and are skipped without it |
| `ma_win.exe pictures` (`App/ma/picturerun.cpp`) | Plays a level by itself, saves pictures of it, and quits |
| `port/picdiff` | Compares two folders of pictures |

**A picture run is the same each time** because the time step is 1/60 second whatever the clock says, the random
numbers start over when the level does, and the pads, keyboard and mouse are ignored. Sound is off. It reads the
settings in `ma_win.ini`, and doesn't change them.

Found on the way, and fixed:

- **Without FFmpeg, the game crashed when it quit.** It closed a movie that was never opened, with a function in a
  DLL that isn't there.
- **Stencil operations in `fdraw` did something else than their names say**, such as zero instead of replace: the
  wrong table was used. It is a bug of the original engine. Nothing in the game uses them, only the test scene.

What was checked:

- **Mines 1, twice in each width:** frames 1, 2, 60, 300, 600 and 1800 are identical, and the same in 32-bit as in
  64-bit. So are two 64-bit runs with the camera in another place.
- **The scenes, twice in 64-bit and once in 32-bit:** all 13 are identical.
- **One blend mode changed on purpose** (`LERP_WITH_ALPHA_OPAQUE`): `picdiff` reported the scenes that use it, and
  mines 1, where only the HUD changed. The text scene missed it at first, because its background was black. It now
  has stripes behind it, and reports it too. The blend mode is back as it was.
- **A normal start** of the 64-bit game still gets to mines 1.
- **64-bit Debug:** the scenes are the same as in Release. Mines 1 is the same in each Debug run, but **not the
  same as in Release**: a pile of rocks and a fence get less light, by up to 62 out of 255. The cause isn't known.
  Until it is, compare Debug only with Debug.
- **Not checked:** other levels, MSAA, and another graphics card. The player stands still in a picture run, so
  nobody shoots. The scenes have no liquids, shadows, fog or lightmaps yet: the pieces that need them add them.

<a id="step-5b-1"></a>

### Step 5b, part 1: mesh structs without Direct3D (2026-12-31)

**The mesh loader, the collision code and the level code no longer include Direct3D.** They only need to know what
is in a mesh's buffers, which is now in `Lib/Canine/mesh/fmeshbuffers.h`.

| Where | What changed |
|---|---|
| `mesh/fmeshbuffers.h` (new) | Strips, clusters, vertex formats, and how many vertices and indices there are. `FMeshBuffers::pRenderMesh` points to the rest |
| `dx/fdx8mesh.h` | Defines `FRenderMesh` for Direct3D 9: the vertex and index buffers. The Vulkan renderer will define its own. The old names of the other structs are typedefs, so the drawing code hardly changed |
| `dx/fdx8load.cpp` | Makes the `FRenderMesh` after Canine has built the mesh |
| `mesh/fmeshload.cpp` | Checks the vertex formats with `fmeshbuffers.h`. `fdx8vb.cpp` doesn't compile if its own structs have other sizes |
| `dx/fdx8mesh_coll.cpp` | Only includes the new header. It's in `dx/`, but has nothing to do with Direct3D, so part 3 keeps it in the shared code |

- **Textures needed nothing.** `ftex.h` already has only a pointer to `FTexData_t`, which `dx/fdx8tex.h` defines.
- **Fields that nothing read are gone** from the mesh in memory: the flags, the bounding sphere, the offset of the
  buffers in the file, the pointer back to the mesh, and the Xbox's push buffer.
- So these structs no longer look like the ones in the file. `fdisc_mesh.h` now checks the offsets that were
  checked against them.

What was checked:

- **The pictures of 5a:** all 13 scenes, and mines 1 at frames 1, 2, 60, 300, 600 and 1800, are identical in 32-bit
  and 64-bit Release. So is one picture with the camera in another place, in 64-bit.
- **64-bit Debug:** the scenes, and mines 1 at frames 60 and 600, are the same as in Debug before. No asserts.
- **Who still reads `d3d9.h`**, from the compiler's records: apart from `dx/`, the shim and the movie drawing, it's
  `fang.cpp`, `frenderer.cpp` and `fRenderSort.cpp` in the engine, and `game.cpp`, `gameloop.cpp` and
  `screenshot.cpp` in the game. The launcher's files read Direct3D 10 headers, but those come from MFC.
- **Not checked:** other levels, and running out of memory while a mesh loads.

<a id="step-5b-2"></a>

### Step 5b, part 2: names and calls (2026-12-31)

**The shared code no longer calls Direct3D by name, and the game no longer includes it.** There are two new headers
in Canine. For now, both are implemented in `Lib/Fang2/dx/`.

| Header | What is in it |
|---|---|
| `render/frenderback.h` | What a renderer has to provide and no other header has: the 16 state functions of `fdraw` with an open and a close, and three for `fRenderSort.cpp` |
| `window/fwindow.h` | The window handle and the focus, for the game. The window itself moved there [later](#step-5c) |

- **`Fdraw.cpp`** had its own prototypes of `fdx8draw_*`. The functions are the same, with the new names.
- **`frenderer.cpp`** kept the fill mode as a Direct3D value. The old renderer now works that out itself, in
  `fdx8_GetFillMode()`.
- **The fog colour for Direct3D is gone.** It was worked out each time, but only lines that were commented out
  used it.

What was checked:

- **The pictures of 5a:** all 13 scenes, and mines 1 at frames 1, 2, 60, 300, 600 and 1800, are identical in 32-bit
  and 64-bit Release. The scenes use wireframe and points too, so they cover the fill mode.
- **64-bit Debug:** the scenes, and mines 1 at frames 60 and 600, are the same as in Debug before. No asserts.
- **A normal start** of the 64-bit game gets to mines 1, with sound and pads, which get the window handle.
- **Who still reads `d3d9.h`**, from the compiler's records: nothing in the game, and outside `dx/` only
  `fang.cpp`, the shim and the movie drawing.
- **Not checked:** switching away from the game and back. The two functions for the focus and the handle only pass
  on what the old ones return.

<a id="step-5b-3"></a>

### Step 5b, part 3: the old renderer in its own library (2026-12-31)

**Which renderer a program has now depends only on the library it links.** `render_dx9` has all of the Direct3D 9
renderer: 13 files of `Lib/Fang2/dx/`, `fmoviedraw_dx9.cpp` and `dx9shim.cpp`. The Vulkan renderer will be a second
library like it.

| What | Where it is now |
|---|---|
| The list of modules to start | New file `Lib/Fang2/fmodules.cpp`, from `dx/fdx8.cpp`. It's shared |
| The renderer's own modules | `dx/fdx8.cpp` starts nine of them, in the order they had. The shared list calls that once, through `frenderback.h` |
| State of Direct3D | Still in `dx/fdx8.cpp` |
| Mouse cursor | The keyboard and mouse code asks `fwindow.h`, instead of `fdx8vid.h` |
| Crash screen | Resets the renderer through `frenderback.h`. It's an Xbox screen, and the PC doesn't use it |
| `sas_user.h` | Moved from `port/dx9shim/` to `Lib/Fang2/`, because the game and the engine include it, and it has nothing to do with Direct3D |

- **The start order changed a little.** The renderer's modules now start together, after `fmesh`. Before, shared
  ones came between them. The window still calls them in the same order, which is what matters: the shaders, for
  example, need the viewports first.
- **The stand-in headers for DirectX 8** are now visible to `render_dx9` only. If shared code includes one, it doesn't
  compile.
- **What Vulkan has to define** is known: the engine and the game use 147 functions and variables of `render_dx9`,
  from the linker's symbols in 64-bit Release. None has a Direct3D name.

What was checked:

- **The pictures of 5a:** all 13 scenes, and mines 1 at frames 1, 2, 60, 300, 600 and 1800, are identical in 32-bit
  and 64-bit Release.
- **64-bit Debug:** the scenes, and mines 1 at frames 60 and 600, are the same as in Debug before. No asserts.
- **A normal start** of the 64-bit game gets to mines 1, with sound, pads and the key bindings.
- **Who reads `d3d9.h`**, from the compiler's records: only `render_dx9`, in both widths. MFC reads
  `d3d9types.h` and Direct3D 10 headers by itself, so those show up for the launcher and two engine files.
- **Not checked:** the mouse in menus and in play, and switching away from the game and back. The new functions
  only pass on what the old ones return. [5c](PORT_PLAN.md#step-5c) tests all of this.

<a id="step-5c"></a>

### Step 5c: the window in Canine (2026-12-31)

**The window, its focus, the mouse cursor and the list of display modes are in Canine now.** They are new code,
without Direct3D, so the Vulkan renderer can use them as they are. `fdx8vid.cpp` went from 3,340 lines to
about 1,700, and only has Direct3D's part left.

| File in `Lib/Canine/window/` | What it does |
|---|---|
| `fwindow.h`, `fwindow_win.cpp` | Makes the window (with a title bar, borderless or full screen), and answers the game about focus, minimising, closing and the mouse |
| `fvidmode.h`, `fvidmode_win.cpp` | Lists the monitors and their modes for the launcher, and finds the one that `ma_win.ini` asks for |

- **The list comes from Windows**, and not from Direct3D. Names, order and modes are the same, so settings that were
  saved before still work. The renderer picks the depth buffer itself.
- **The mouse in a scaled picture:** the renderer tells the window where its picture is, with black bars or not, and
  the window works out which pixel the mouse is on.
- **The screen saver:** the old code turned it off for all of Windows, and always turned it on at the end, even for
  someone who has it off. The window now only keeps the monitor awake while the game has the focus.
- **Gone, because nothing used them:** the mouse callbacks, the cursor drawn by Direct3D, and `hWnd`,
  `bAllowPowerSuspend` and `pFcnSuspend` in `FVidWin_t`.

What was checked:

- **The list of modes** against Direct3D 9's, in both widths: the same two monitors, with the same 44 and 22 modes.
- **The pictures of 5a:** all 13 scenes, and mines 1 at frames 1, 2, 60, 300, 600 and 1800, are identical in 32-bit
  and 64-bit Release. 64-bit Debug also draws the same as before, without asserts.
- **The game before this step, next to the new one**, in 64-bit, with the same mouse and key presses in mines 1. It
  ran in a window, borderless on the second monitor, borderless with black bars, and full screen on the main
  monitor. Turning with the mouse, pointing and clicking in the pause menu, and closing the window work the same.
  So do switching away and back, and minimising, but only in a window and borderless.
- **The main menu:** the pointer follows the mouse, in a window.
- **Sound, pads and key bindings** start as before.
- **Not checked:** a real controller, a screen saver that comes on, and 32-bit in the other window modes.

The comparison also showed that Alt+Tab out of full screen ended the game, before this step too. That is
[fixed](#full-screen-reset).

<a id="full-screen-reset"></a>

### Full screen survives Alt+Tab (2026-12-31)

**The old renderer can get its device back now.** Direct3D 9 takes it away when a full screen game loses the
screen. Before, Alt+Tab out and back ended the game with a crash. At 1280x720 on the second monitor, the game even
ended as soon as the level started.

- **The cause:** Direct3D only resets when every render target is released, and none was. The two lines that put them
  in the list for it have been commented out since the original.
- **The fix:** `fdx8tex.cpp` has a list of its own for them. A target leaves it when its level unloads, so the list
  never points at freed memory. The old list had no way to do that.
- **Two mistakes that never showed**, because the code never ran: it made cube maps again as flat textures, and it
  gave targets that share a depth buffer one each.
- **The log** has a line for each reset: `fvid: the device was lost, and reset (00000000)`. Any other number is
  Direct3D's error, and then the game still ends.

What was checked:

- **Alt+Tab out and back, three times in a row**, in 64-bit, full screen on the main monitor and on the second one.
  The game goes on, and shadows, light and fog look the same. On the second monitor, Direct3D resets a few times
  more than that, also when the level starts. We don't know why, but it does no harm.
- **A reset every 50 frames**, with a temporary change: mines 1 has the same pictures as without, in 32-bit and
  64-bit Release and 64-bit Debug. So has coliseum 1 in 64-bit, which has render targets of its own.
- **Resets after leaving a level**, and after restarting it, also work.
- **Without resets**, the 13 scenes and mines 1 are identical to before.
- **Not checked:** Ctrl+Alt+Del, a UAC prompt, and Alt+Tab while a level is loading or a movie plays.

<a id="step-5d-1"></a>

### Step 5d, part 1: a second program that draws nothing (2027-01-01)

**The build makes `ma_win_vk.exe` beside `ma_win.exe`.** It is the whole game, with Canine's new renderer in place of
Direct3D 9. This part doesn't use Vulkan yet, so the window stays black. Sound, controls, levels and menus work.
`rendertest_vk` is the same for the test scenes. The game's programs have other names since
[part 4](#step-5d-4): `ma_win.exe` is the one with Vulkan now.

The new library, `render_vk`, is in `Lib/Canine/vk/`. Some of it is finished, because the game needs it to run:

| File | Works | Draws nothing yet |
|---|---|---|
| `fvid_vk.cpp` | The window, the frame counters, the overlays at the end of a frame | Screenshots were black until [part 2](#step-5d-2) |
| `fviewport_vk.cpp` | All of the maths: what is visible, and where something is on the screen | Clearing came with [part 2](#step-5d-2) |
| `ftex_vk.cpp` | Loading, making and finding textures, with their sizes | The pixels aren't kept |
| `fmesh_vk.cpp` | Loading meshes, with the vertices for collisions | Meshes |
| `fdraw_vk.cpp`, `fsh_vk.cpp`, `frenderback_vk.cpp`, `movie/fmoviedraw_vk.cpp` | | Shapes, text, materials, shadows, liquids, point sprites, movies |

- **The log lists what is missing:** a function that should draw logs its name the first time, like
  `fvk: not drawn yet: fdraw_PrimList`.
- **Full screen is a window that covers the monitor.** Vulkan doesn't have to take the screen over, as Direct3D 9
  does. So Alt+Tab can't lose the device, and the monitor keeps its own resolution.
- **The game is compiled once**, and linked into both programs (`ma_game` in `App/ma/CMakeLists.txt`).

What was checked:

- **The same game:** with temporary code in both programs, the position, direction and health of everything in the
  level was compared every 20 frames. Mines 1 is the same to the last bit for 1,800 frames, in 32-bit and 64-bit
  Release. So is coliseum 1 for 900 frames, in 64-bit. The logs of mines 1 only differ in the renderer's own lines,
  times, addresses and some sizes of memory.
- **The viewports:** 20 of them in all three types, with 400 points and spheres each. Places on the screen, sizes and
  visibility are identical. One angle differs in its last digit, in 32-bit.
- **Debug:** mines 1 runs in 64-bit without asserts.
- **The start:** the three logo movies run to their end, and the main menu loads, in 64-bit Release. Full screen
  covers the second monitor. Closing the window ends the game.
- **Direct3D 9 is unchanged:** all 13 scenes, and mines 1 at frames 1, 2, 60, 300, 600 and 1800, are identical in
  both widths. Mines 1 is too in 64-bit Debug.
- **No Direct3D in it:** the compiler's records show that `render_vk` reads no Direct3D header. From `dx/` it only gets
  `fdx8data.h`, which `fdata.h` includes for everyone. That has structs of the game's files.
- **Not checked:** playing with the controls, split screen, and Alt+Tab.

<a id="first-draw"></a>

**Found on the way, and fixed afterwards:** both Debug programs stopped at the start, before the logo movies, with an
assert in `wpr_languageselect.cpp`. The port draws more often than the game updates, so a screen could be drawn
before its first update. The language screen isn't ready for that. Release got past it in our runs, but there it
could have read from a null pointer. The game loop (`App/ma/gameloop.cpp`) now keeps the last picture until a new
screen has been updated once, as on the Xbox. Checked in 64-bit Debug, in both programs: the movies run, and the main
menu loads, without an assert. Mines 1 has the same pictures as before, in both widths.

<a id="step-5d-2"></a>

### Step 5d, part 2: the device and the frame (2027-01-01)

**`ma_win_vk.exe` uses Vulkan now** (it is `ma_win.exe` since [part 4](#step-5d-4)). It picks a graphics
card, clears the picture to the colours the game asks for, shows it in the window, and saves it in screenshots.
Everything else still draws nothing, so levels are black.

| File in `Lib/Canine/vk/` | What it does |
|---|---|
| `fvk_device.cpp` | Starts Vulkan, picks the graphics card, and has the memory allocator |
| `fvk_swapchain.cpp` | The images that the window shows. They are made again when the window changes |
| `fvk_frame.cpp` | The picture and its depth, clears, two frames in flight, showing, and reading back for screenshots |
| `fvk_libs.cpp` | Compiles volk and Vulkan Memory Allocator |

- **The picture has the game's own size**, and is then copied to the window, with black bars if the shape is another
  one. The mouse follows that.
- **The card:** it needs Vulkan 1.3. One of its own goes before one in the processor, and of two equal ones, the first
  one that Windows gives is taken. The log has its name and driver.
- **Without Vulkan 1.3**, the game says what is missing at the start, points to Direct3D 9, and quits.
- **Vsync** waits for the monitor. Without it, pictures are shown at once. Every second refresh isn't possible in Vulkan,
  so that counts as vsync.
- **If the graphics card stops working**, the game logs it and ends. It doesn't try to start again.
- **Debug builds check every call** with Vulkan's validation layer, if it is installed. Messages are in the log, after
  `fvk: validation`. The layer only exists for 64-bit, and it is slow enough for movies to skip some frames.
- **Vulkan Memory Allocator came earlier** than planned, because the picture needs memory already. [Part 3](#step-5d-3) has the rest.

What was checked:

- **Clears:** the new scene `clears` fills the picture and 12 overlapping parts of it. Direct3D 9 and Vulkan make the same
  picture to the last pixel, in 32-bit, 64-bit and Debug.
- **The window**, with temporary code in `rendertest_vk` that read the colours back from the screen, in 64-bit Debug with
  validation: other sizes with bars on either side, 60 sizes in 60 frames, minimising, another mode, and borderless. The
  colours and the middle of the mouse were right each time. A screenshot works while the window is minimised. Vsync gave
  the 144 pictures a second of the monitor.
- **Validation:** no message in those, in the scenes, in mines 1, or from the movies to the main menu. A barrier that was
  taken out on purpose was reported.
- **The game:** mines 1 runs for 1,800 frames in both widths. The movies run, without skipping a frame in Release, and the
  main menu loads.
- **What can go wrong:** without `vulkan-1.dll`, without a driver, and with a card that is too old, the message comes up.
  For the last one, the program asked for Vulkan 1.5 for a moment. When the card was made to fail after 200 frames, the
  game ended by itself.
- **Direct3D 9 is unchanged:** the 13 older scenes and mines 1 are identical in both widths.
- **Not checked:** a card that isn't from NVIDIA, a PC with two cards, playing with the controls, and Alt+Tab in the game.

<a id="step-5d-3"></a>

### Step 5d, part 3: memory and uploads (2027-01-01)

**The Vulkan renderer can put data on the graphics card.** Nothing looks different yet: textures and shapes
([5e](PORT_PLAN.md#step-5e)) are the first to use it.

| File in `Lib/Canine/vk/` | What it does |
|---|---|
| `fvk_memory.cpp` | Makes and destroys buffers and images, and hands out memory for data that lasts one frame |
| `fvk_upload.cpp` | Fills buffers and images, with all sizes of a texture |

- **Data for one frame**, such as the vertices of text, goes into a buffer that each frame fills anew. It starts with 4 MB,
  and grows if a frame needs more.
- **Uploads work at any time**, also while a frame is being drawn. The card does them before it draws that frame. So if
  something is drawn, changed and drawn again in one frame, both show the change.
- **Loading a level** can upload more than fits in memory twice. Above 32 MB, the loading waits until the card has
  copied what is there.
- **Destroying** something takes effect when the card has finished the frames that may use it.
- **Memory comes in pieces of 32 MB**, and not the normal 256 MB, to leave room in 32-bit.

What was checked:

- **Random use**, with temporary code in `rendertest_vk`: 600 frames that make, change and destroy buffers and images, some of
  them while the card still had to read them. The images had six formats, compressed ones too, any size up to 512, and all
  their levels. The card copied everything back, and all 14,367 comparisons were right, in both widths. One frame
  uploaded 200 MB.
- **Validation:** no message in 300 frames of that. When things were destroyed at once on purpose, it was reported.
- **Real data:** temporary code uploaded all 275 texture files while mines 1 loaded, in 32-bit, and in 64-bit Debug with
  validation.
- **The same pictures as before:** the scene `clears` and mines 1 in the new program. Direct3D 9 draws mines 1 the same in
  both widths.
- **Not checked:** a card that isn't from NVIDIA, and running out of memory.

<a id="step-5d-4"></a>

### Step 5d, part 4: the switch (2027-01-01)

**A setting picks the renderer.** There is one program for each, and either one can be started. If the other one has the
renderer to use, it starts that and ends.

| Program | Renderer | Name until now |
|---|---|---|
| `ma_win.exe` | Vulkan, which [only draws shapes and text yet](#step-5e-3) | `ma_win_vk.exe` |
| `ma_win_dx9.exe` | Direct3D 9 | `ma_win.exe` |

- **The setting** is `RENDERER` under `[VIDEO]` in `ma_win.ini`. It can be `dx9` or `vulkan`.
- **The command line** goes before the setting, for example `ma_win.exe play vulkan`.
- **Without either, it's `dx9`**, until Vulkan draws everything ([5p](PORT_PLAN.md#step-5p)). So `ma_win.exe` still plays
  as before.
- **A picture run** waits for the other program, and passes its exit code on.
- **Only one of the two** can run at a time, apart from picture runs. They share the settings and the log.
- **Visual Studio** starts `ma_win_dx9`, and gives each program its own word, so the debugger stays with the one it started.
- **If the other program is missing**, or has the wrong name, the game says so and quits.
- **Without Vulkan 1.3**, the message now names the setting.

The code is in `App/ma/rendererswitch.cpp`.

What was checked:

- **The command line:** both programs, with and without `vulkan`, in both widths. The pictures of mines 1 were the right
  renderer's each time. Those of Direct3D 9 are the same as before.
- **The setting:** `vulkan`, `dx9` and a word that means nothing, with the launcher, in 64-bit Debug. Also a word on the
  command line against the setting, and a second start while the game was open.
- **Problems:** the other program missing, the Direct3D 9 program renamed to `ma_win.exe`, and the exit code of a picture
  run that fails.
- **Validation:** no message in mines 1.
- **The test scenes** are the same as before, in 64-bit.
- **Not checked:** starting from Visual Studio, and the new text of the message without Vulkan 1.3.

<a id="step-5e-1"></a>

### Step 5e, part 1: shapes without textures (2027-01-01)

**Vulkan draws its first shapes.** In mines 1, those are the charge of the battery and the blips on the radar. Everything
with a texture is still missing, and so are text and meshes.

- **`fdraw_vk.cpp`** remembers the states, and gives them to the card with each shape.
- **`fvk_pipeline.cpp`** makes pipelines when they are first needed. The log says how many there were, and how long the
  slowest took.
- **The shaders** are in `Lib/Canine/vk/shaders/`. The build compiles them with `glslc` from the Vulkan SDK.
- **The half pixel and the y axis** are handled in `fviewport_vk_Apply`, and nowhere else.
- **Lines** need the extension `VK_EXT_line_rasterization` to cover the same pixels as in Direct3D 9. Without it, they are
  a little different.

`rendertest` has three new scenes: `edges`, `alphasteps` and `depthplain`.

| Scene | Against Direct3D 9 |
|---|---|
| `blending`, `clears`, `depthplain`, `edges`, `stencil`, `tests` | The same |
| `alphasteps` | 0.34% of the pixels differ. Right between two of the 256 steps, Direct3D 9 is about 1/16 of a step later |
| `primitives` | 16 pixels differ, which are the points. Direct3D 9 draws none, because their size is set to 0. The game has no points |
| The others | Need textures, text or meshes |

<a id="depth-bias"></a>**Depth bias works in the Direct3D 9 renderer now.** It keeps decals in front of the wall they are on.
Direct3D 8 wanted a whole number from 0 to 16, and Direct3D 9 wants a fraction. `port/dx9shim` had a function to convert
it, but nothing called it, so the bias did nothing. It was like this when we forked. `fdx9_SetRenderState` converts it
now.

- **How much** one level moves something is a guess that `port/dx9shim` already had. Direct3D 8 left it to the graphics
  card. Vulkan uses the same value.
- **New pictures to compare with:** the fix changed `depth`, `depthplain` and one pixel of `meshes`. In mines 1, it
  changed 1 or 2 pixels in 4 of 6 pictures.
- **The rest of `fdx8draw.cpp`, `fdx8viewport.cpp` and `fdx8xfm.cpp`** was compared with the original source. The states
  and matrices are still the original ones, apart from changes that were already known.

What was checked:

- **The scenes:** the Vulkan pictures are the same in 32-bit, 64-bit and 64-bit Debug.
- **Mines 1 with Vulkan:** the pictures are the same in all three too.
- **Direct3D 9:** before the depth bias was fixed, the older scenes and mines 1 were the same as before. With the fix, the
  pictures are the same in 32-bit and 64-bit. Mines 1 in 64-bit Debug differs from Release, as it
  [did before](#step-5a).
- **Validation:** no message in the scenes, in mines 1 and in the main menu.
- **Not checked:** drawing triangles as lines or points, which only a debug setting does, and a card without the
  extension for lines.

<a id="step-5e-2"></a>

### Step 5e, part 2: textures (2027-01-01)

**Vulkan draws textures, so the shapes of the HUD are there.** In mines 1, those are the radar, the battery, the crosshair
and the weapons. Text and meshes are still missing.

- **`ftex_vk.cpp`** gives every texture an image on the graphics card, with all its mipmap levels. The game's own textures
  have their pixels in the order that the Xbox liked, and are sorted when they are loaded.
- **`fvk_texture.cpp`** is one table with all textures, and a draw only says which one it wants. It has room for 4095.
  Mines 1 needs 276, and the log says how many there were.
- **The 10 other colour functions** are in `fdraw.frag`. If no texture is set, the shape keeps its own colour, as in
  Direct3D.
- **Generated texture coordinates** are calculated by the processor, in `fdraw_vk.cpp`. It copies these vertices anyway,
  and the constants of a draw have no room for another matrix.
- **No format has to be converted.** The game's compressed formats need a graphics card that can read them, and the table
  needs one too. If the card can't, the game says so when it starts.
- **Textures that the game changes** get a new image each time, so what was already drawn stays as it was. Only the bump
  maps of liquids are changed by the game, and those come in [5n](PORT_PLAN.md#step-5n).

`rendertest` has five new scenes: `texshapes`, `filters`, `texcoords`, `colorsheet` and `texchanges`. It also has
`anisotropy=N` now.

| Scene | Against Direct3D 9 |
|---|---|
| `colorfuncs`, `depth`, `filters`, `texchanges`, `texshapes`, `textures` | The same |
| `colorsheet` | One pixel differs, by 1 of 255 |
| `texcoords` | 0.04% of the pixels differ, by 1 of 255 |
| The scenes of [part 1](#step-5e-1) | As before |
| `lights`, `meshes`, `meshes_blended`, `pointsprites`, `rendertarget`, `text` | Need text, meshes, point sprites or render targets |

**With anisotropic filtering, Direct3D 9 looks a little sharper.** It keeps using the larger mipmap
levels for longer than Vulkan. Passing the level's bias in another way changed nothing, so this seems to be a choice of NVIDIA's
Direct3D 9 driver. It is off by default, and the original game didn't have it.

What was checked:

- **The old texture code**, `fdx8tex.cpp`, was compared with the original source. No mistake was found in it, and nothing
  in the Direct3D 9 renderer changed.
- **The scenes:** the Vulkan pictures are the same in 32-bit, 64-bit and 64-bit Debug.
- **Mines 1 with Vulkan:** the pictures are the same in all three too. Where the HUD covers the level completely, they
  are the same as with Direct3D 9.
- **Direct3D 9:** the older scenes and mines 1 are the same as before, in 32-bit and 64-bit.
- **Validation:** no message in the scenes, with and without anisotropic filtering, in mines 1 and in the main menu.
- **Not checked:** the loading screen, which on PC is a movie with text over it, graphics cards of other makers, and the
  two effects that use generated coordinates in the game, which are shockwaves and a shell around a bot.

<a id="step-5e-3"></a>

### Step 5e, part 3: text and the glow around lights (2027-01-01)

**Vulkan draws all text, and the glow around lights.** That was the last part of [5e](PORT_PLAN.md#step-5e). Meshes are
still missing, so there is no level yet. The rows of the main menu are meshes too, and come with
[5g](PORT_PLAN.md#step-5g).

- **Text** is in `fdraw_vk.cpp`. The letters go straight to the graphics card. The old code borrows the memory for them
  from a pool, which other effects share.
- **The glow** is in `fcorona_vk.cpp`. It fades out when something is between the camera and the light. The numbers are
  the ones of the original game.
- **The texture for lights without one of their own** is made in `fsh_vk.cpp`, as before. The spotlights of
  [5l](PORT_PLAN.md#step-5l) need it too.
- **Shapes and text have no fog, and never had any.** The original turns off Direct3D's own fog, and only works out a
  colour for it that nothing uses. The fog in the levels is drawn in another way, in [5j](PORT_PLAN.md#step-5j).

`rendertest` has a new scene, `glows`: near and far lights, fading, a fixed size in the level, and with textures.

| Scene | Against Direct3D 9 |
|---|---|
| `glows`, `text` | The same |
| The scenes of [part 1](#step-5e-1) and [part 2](#step-5e-2) | As before |
| `lights`, `meshes`, `meshes_blended`, `pointsprites`, `rendertarget` | Need meshes, point sprites or render targets |

The old code was compared with the original source. The move to Direct3D 9 made no mistakes here, so nothing in that
renderer changed. Two things look like mistakes of the original game itself:

- **The wrong texture for a glow.** If two lights have the same texture, and one without a texture is drawn between
  them, the second gets the default one too. Vulkan draws the right one, and Direct3D 9 still does it like the original.
  It can hardly ever show: only one object, `gwdmdetpack`, has a glow without its own texture.
- **Lights that shine in one direction** compare it with the wrong numbers of the camera to see if they are turned
  towards it. The GameCube version does the same, so both renderers keep it.

Only mines 2 has glows in the level itself, 36 of them. Three objects have one, and so do some effects that the code
makes, such as rockets.

What was checked:

- **The scenes:** the Vulkan pictures are the same in 32-bit, 64-bit and 64-bit Debug.
- **Whether a light can be seen:** in the first 900 frames of mines 2, both renderers decided the same for each light, and
  faded it by the same amount. That was logged 12,415 times.
- **The glow in mines 2:** all of them are too far away to show in those frames. With a shorter distance, just for this
  test, the glow was on its lamp.
- **Text in mines 2:** the box with "Transmission from Colonel Alloy" is the same as with Direct3D 9, in 5 pictures.
- **Mines 1 with Vulkan** is the same as after part 2. It has no text or glow in these pictures.
- **Direct3D 9:** the older scenes and mines 1 are the same as before, in 32-bit and 64-bit.
- **Validation:** no message in the scenes, in mines 1 and 2, and in the main menu.
- **Not checked:** the glow of rockets and bots, the text of the pause screen, the loading screen, and graphics cards of
  other makers.

<a id="screenshots"></a>

### Screenshots without Intel JPEG (2026-12-31)

**Both builds save F12 screenshots as JPEG with [stb_image_write](https://github.com/nothings/stb).** It works
on any platform, and is in the repository, in `port/stb`. Intel's library was the last
proprietary one in the game's build, and only existed as 32-bit.

- **`ScreenGrab.cpp`** calls it with a quality of 95. The TGA choice in the launcher is still there, and its code
  didn't change.
- **Intel's library and header** are gone from `App/ma/win`. The old tools in `App/MAI` and `App/jaws`, which
  aren't built, still have their copies.
- **`/SAFESEH:NO` is gone** from the 32-bit build. Only Intel's library needed it, and both 32-bit exes now have
  the table of safe exception handlers.

Measured on one 1280x720 frame of mines 1, in 32-bit:

| | Size | Time | Likeness (PSNR) |
|---|---|---|---|
| Intel JPEG, as the game used it | 574 KB | 72 ms | 45.2 dB |
| stb, quality 95 | 246 KB | 35 ms | 45.4 dB |
| stb, PNG (not used) | 1,207 KB | 148 ms | Exact |

- **In the game:** F12 was pressed twice in mines 1 in all four builds. Each press saved the next numbered file, and
  size and colours match the screen.
- **Not checked:** saving as TGA, a series of screenshots, and a render scale of 2.

<a id="canine-modules"></a>

### Canine: modules replaced so far

**Canine**, our own engine, lives in `Lib/Canine/`. Small candidates for the next
swaps are in [`FIRST.md`](../Lib/Canine/FIRST.md).

| Module | Canine files | Replaces | State |
|---|---|---|---|
| Maths | `math/fmath*` | `fmath*` (not `fmath_rand.cpp`), `dx/fdx8math*`, `dx/fdx8gcmath_*`, `fsintbl` | Built and compared (2026-12-31). Mines 1 runs with it in 32-bit |
| CPU detection | `system/fcpu*` | `fcpu.h`, `dx/fdx8cpu.cpp` | Built and [tested alone](#step-2a) (2026-12-31). Mines 1 runs with it in 32-bit |
| Mesh loading | `mesh/fmeshload*`, `mesh/fmeshreg*`, `mesh/fmeshbuffers.h` | Most of `dx/fdx8load.cpp`, which stays in the build for [the rest](#step-2b-3b), and the code in `fshaders.cpp`, which keeps its tables | Built and compared on all retail meshes (2026-12-31). Mines 1 runs with it in 32-bit |
| Sound effect and particle loading | `sound/fsndfxload*`, `particle/fparticleload*` | The file reading in `fsndfx.cpp` and `fparticle.cpp`, which stay in the build | Built and compared on [all retail files](#step-2b-6) (2026-12-31). Mines 1 runs with it in 32-bit |
| Animation loading | `anim/fanimload*` | The file reading in `fanim.cpp` and `fcamanim.cpp`, which stay in the build | Built and compared on [all retail files](#step-2b-4) (2026-12-31). Mines 1 runs with it in 32-bit |
| Level loading | `world/fworldload*` | The reading of visibility data and objects in `fvis.cpp` and `Fworld.cpp`, which stay in the build | Built and compared on [all retail levels](#step-2b-5) (2026-12-31). Mines 1 runs with it in 32-bit |
| Script conversion | `script/fscriptconv*` | Nothing. [New](#step-3a), for Pawn | Built and compared on all retail scripts (2026-12-31). Used during the build |
| Running scripts | `script/fscriptvm*` | The loading and calling in `FScript.cpp` and `FScriptInst.cpp`, which stay in the build. The VM itself is [Pawn](#step-3b) | Built and compared with the old VM in mines 1 (2026-12-31) |
| Script handles | `script/fscripthandle*` | Nothing. [New](#step-3c): natives used to cast pointers to cells | Built and compared on all retail scripts and in mines 1 (2026-12-31) |
| Window and display modes | `window/fwindow*`, `window/fvidmode*` | The window, focus, cursor and mode list in `dx/fdx8vid.cpp`, which keeps the device | Built and [compared](#step-5c) with the old one in the game (2026-12-31) |
| Renderer, for Vulkan | `vk/*`, `movie/fmoviedraw_vk.cpp` | Nothing yet. It will replace the library `render_dx9` | [Only draws shapes, text and glows yet](#step-5e-3), in `ma_win.exe` (2027-01-01) |
| Movies | `movie/fmovie*` | `fmovie2.h`, `dx/fdx8movie2.cpp` and Bink | Built and [tested](#step-4c) alone and in the game (2026-12-31) |
| Disc file layouts | `disc/fdisc_*` | Nothing whole: the loaders use it to read their files. Textures, fonts, game data, meshes, sounds, particles, levels, animations, AI paths and scripts so far | Built and compared on all retail files: [textures, fonts](#step-2b-1), [game data](#step-2b-2), [meshes](#step-2b-3a), [sounds and particles](#step-2b-6), [levels](#step-2b-5), [animations](#step-2b-4), [AI paths](#step-2b-7), [scripts](#step-3a) (2026-12-31) |

<a id="canine-maths"></a>

### Maths: what was checked (2026-12-31)

**None of Fang2's code is in it.** Every function uses a compiler intrinsic or
the C++ standard library where one does the job, and is newly written where none
does. What it still shares with Fang2 is the interface: names, parameters, member
layouts and constant values, which a drop-in needs until the pivot. The people
who wrote it had read the original, so it is a rewrite, not a clean-room one.

- **From the standard library:** sine, cosine, arctangent, arccosine, `fmod`,
  `pow`, the bit functions (`<bit>`) and the float checks. These replace Fang2's
  tables, including `fsintbl`, which is no longer built.
- **From SSE intrinsics:** vector, matrix and quaternion products, square roots,
  and the fast approximate `1/x` and `1/sqrt(x)`.
- **Newly written:** matrix inverses, matrix to quaternion, slerp, building
  rotations, the shapes in `fmath_geo`, the random directions and points, CRC-32
  and table lookups.

A test program ran every public function, old and new, on the same random and
extreme inputs: 7.7 million values in 1,780 cases, at both x87 precisions, and
again unoptimised and as x64. Class sizes and member offsets match. Apart from
rounding in the last digits, these are the differences:

| What | Difference |
|---|---|
| Sine, cosine | Up to 4.2e-7 within half a turn, all of it the old table's error. The old error grows with the angle: 0.0008 at 10,000 radians |
| Arctangent, arccosine | Up to 0.00015 and 0.00084 radians, the old tables' error |
| Slerp | Up to 0.0004, from the arctangent. Against exact answers the new one is slightly closer |
| Matrix inverse | Rounding only, unless the matrix can hardly be inverted. Old and new are then equally far off |
| `fmath_Abs` on a negative `s32` | The old one only cleared the sign bit, which is wrong. `fDataStreaming.cpp` is the only user, on ages that are normally positive |
| `fmath_ApproxUnitPow` | Exact now, where the old one was off by 0.025 or more. Nothing calls it |
| `CFMtx44A::MulPoint` and `MulDir` on a `CFVec4A` | The old assembly used x and y again in place of z and w. Nothing calls them |
| `CFMtx44 * f32` | The old one set the fourth column to zero. Nothing calls it |
| `Cross`, with the x87 unit at 53 bits | Rounding. At 24 bits it matches exactly. Which one the game thread runs at was not checked |

- **Kept on purpose:** oddities that callers may rely on, each with a comment.
  `CFQuatA::Negate` gives the inverse rotation, `CFQuat::m_Identity` is all zeros,
  and `CFMtx43A::ReceiveInverse` leaves a 1 in the position's `w`.
- **Left out:** functions, macros and tables that nothing uses, such as the slerp
  with two weights.
- **Speed:** the library calls are slower than the old tables. Sine takes 14 ns
  instead of 4, arctangent 45 instead of 5, `fmod` 15 instead of 2. The effect on
  the frame rate was not measured.
- **Start-up order:** Debug sets the maths constants at run time, and moving them
  to another library made them run after `FQuatSLERP_aoPool`, which copies one.
  They now use `#pragma init_seg( lib )`, so they come first.
- **Builds:** 32-bit Debug and Release, 0 errors, no warnings from Canine's own
  files.
- **In the game:** not run at the time. Since then the 32-bit build has run mines 1
  with it, during step 2b.

## Working rules

- **Coding assistants never commit.** Make one self-contained change, verify
  it, and report back. The maintainer reviews it, commits it, and says what
  comes next.
- Take the steps in order, and don't mix them in one change.
- Fix Fang2 in place when the change is simple. Otherwise rewrite the module in
  Canine, following the rules for a swap in the plan: a whole module, drop-in,
  with the old files kept, marked deprecated and not built.
- Game code stays in `App/ma` and never moves into Canine.
- Canine's `.cpp` files are C++23; headers shared with Fang2 or the game stay
  C++14. Bringing the remaining old code up to C++23 is a later phase, so don't
  mix it into the four steps.
- Say what was verified and how. Building is not the same as running,
  especially for 64-bit.
- Retail data is ground truth; check it with the tools in
  [`retail-data-audit.md`](retail-data-audit.md) rather than guessing or
  hand-counting.

Carried over from metal-arms-pc:

- Never launch `ma_win.exe` without asking first, and never blanket-kill
  `ma_win` processes (only ones you started in the same call).
- Release to play, Debug to diagnose.

## Where things are

- Paths are relative to the repository root. Build output (`build\<Config>\`)
  and retail assets (`assets\`) are in folders beside the repository.
- Docs, in `docs\`: PORT_PLAN.md, BUILD.md, STATUS.md (this),
  retail-data-audit.md, laser-field-mapping.md, retail-vocab-tables.txt.
- Build: `CMakeLists.txt` and `CMakePresets.json`, plus one `CMakeLists.txt` in
  each of `Lib\Canine\`, `Lib\Fang2\`, `App\ma\`, `port\pawn\`,
  `port\shasm\` and `port\scriptconv\`.
- Port-specific code: `port\` (dx9shim, shasm, crashlog, xbevocab,
  audio, openal, menuart). Engine changes are marked `PC port:` in comments.
- Engine: `Lib\Fang2\` (original) and `Lib\Canine\` (ours, taking over
  module by module).

---

# Inherited log (metal-arms-pc, up to the fork)

Everything below was written for metal-arms-pc and is kept because the game
code is the same. When reading it:

- "The owner" is metal-arms-pc's owner, and "confirmed" means on their
  machine. Nothing below has been retested in this fork.
- It describes the 32-bit Direct3D 9 build. Its "Next work" list is the
  game-side backlog, behind the four steps above.
- Commit messages carry the detailed reasoning for each change.

## Working (confirmed in game by the owner)

Builds on VS2022 (DX8->DX9 shim, SM1 shader assembler); boots through the
dev shell; menus with an Xbox-style pad; level 1 plays through the elevator
into combat; AI moves and fights; triggers, doors, checkpoints; F12 JPEG
screenshots; crash/hang logs; 1080p. Sound plays through OpenAL (Automatic
picked HRTF on the owner's headphones). Level 2 plays through. The main
menu's "Quit Game" row draws as art matching Campaign and MultiPlayer
(2026-09-20). MSAA works, including on top of render scale 2
supersampling, and a save into level 3 loads (2026-09-21) Level fog
works (mines 1, 2026-09-21). Not yet
retested: playing from mines 2 straight into mines 3.

## Owner test run 2026-09-13 (two Runs in one shell session)

- Run 1 tried the retail front end: `wpr_system::_Init()` rejected retail's
  phrase table counts -> `launcher_LoadFailure`. Fixed (phrase remap, below).
- Run 2, Development Mode -> mines: crash in `fmovie2_MovieExists` - the
  movie filename table from run 1 was freed but never forgotten. Fixed.
- Found in that log and fixed: every collision material failed to parse
  (retail has a sixth value; vocabcmp had matched a table tail), and the
  in-game phrase table was misaligned from the third string on (retail moved
  the "Press Y to..." prompts), so pause-menu and HUD text was wrong.
- Still to check: whether sounds, music, particles, KB/M etc. worked in run
  2 before the crash - the list below is otherwise unconfirmed.

## Owner test run 2026-09-13, second report

Owner: mouse look feels great; audio works; but mouse click could not shoot,
sound effects were very quiet against loud music and ambience, and the
retail front end still ended on the "problem with the disc" screen.

- **Fire / all gameplay keys**: `CPauseScreen::Work` runs every gameplay
  frame (it returns early when inactive), and its menu-binding request sat
  above that return, so `[MenuBindings]` was active for the whole game -
  Mouse1 had no binding, WASD drove the menu set's stick. The request now
  sits below the inactive check. Menu Work functions that are loop handlers
  are fine; anything called every frame must request only while showing.
- **Quiet effects**: the Xbox driver gives 3D buffers a rolloff curve
  (`SetRolloffCurve`, 11 points from FAUDIO_MIN_RADIUS to the outer radius);
  desktop DirectSound only has inverse-distance rolloff from 1 ft (-26 dB at
  20 ft), and the PC build also cut every 2D sound to x0.1. Now the listener
  rolloff factor is 0 and fdx8audio applies the Xbox curve as volume
  (`_RolloffCurveGain`, 20 dB/decade), and the 2D hack is gone. Check effect
  loudness against music, that distant sounds fade out at their radius, and
  menu/UI sounds (2D, now 25 dB louder).
- **Retail front end**: after the phrase remap it failed on
  `Screen_Table_Names` (retail: 37 screens x 6 names - meshes are per
  platform too - vs the source's 35 x 5; retail dropped "rename space" and
  added three error screens). Mapped in `wpr_system.cpp`
  (`_anWprRetailScreenIndex`). `port/xbevocab/wrapcheck.pl` replays the
  per-screen text/mesh/button table checks offline against the MST: all 102
  retail tables pass for wrappers$ and IGwrappers$. The next check would have
  failed too: retail shipped 14 multiplayer maps (WE13multi13 cut, others
  reordered - taken from the retail XBE level table), so `level_unlocking`
  (10 entries) failed `_InitUnLockInfo`; `level.cpp`/`level.h` now match
  retail. Controller config, level name, DeathMatch, music, GUI bank and
  sound tables were checked and fit. Not checkable offline: anything after
  `_Init` (profiles, startup screen).
- **Third report (2026-09-14)**: retail mode played level 1 to the end, then
  the load failure screen again. `wpr_levelcomplete` loads font `TFHarials$`,
  which retail doesn't ship (retail's XBE never names it - retail reworked
  the screen with a "LevelCompletePhrases" table); it now prints with font
  '1' (tfharialw$). Its phrases (Enemies Destroyed etc.) map correctly. The
  two "Invalid file handle" lines on that screen are CamBot near/far plane
  lookups after the level file is gone - harmless. Next: saving at the
  level-complete screen and loading level 2 are untested.
- **Elevators reversing mid-descent, bouncing on lifts**: `CBot::HandleCollision`
  probed down `10 ft/s * dt` to keep grounded bots on the floor, but a foot
  impact leaves the sphere 0.026 ft above it, so above ~385 fps the probe
  missed. Bots flickered ground/air (bounce) and dropped their sticky parent,
  and `CDoorEntity::LiftPathBlockedCallback` treats a non-sticky bot below the
  lift centre as an obstruction -> `ForceGotoPos` back. Probe floored at the
  60 Hz distance. If lifts still misbehave, get the FPS readout and try
  `FRAME RATE CAP=60` to tell frame rate from anything else.
- **Custom resolution reset to 800x600**: `CVidMode::SelectDefaultsInCombos`
  selected the saved mode with SetCurSel (no change notification), so the
  highlighted mode stayed the combo default - the largest mode up to 800
  wide - and OK saved it. Fixed; the default is now the desktop resolution.
- Owner (2026-09-14): frame rate was ~320 fps (so lifts were more than the
  ground probe - see below); "the internal tick rate needs to be consistent";
  dev cheats and debug readouts off in retail mode; pause-menu cursor box
  misaligned at 16:9.

## Game timing: fixed 60 Hz tick (2026-09-14, untested in game)

The Xbox production loop governed at 59.94 fps, so every piece of game logic
was tuned to that step. The PC now simulates in exact 1/60 s ticks whatever
the frame rate; no more per-system framerate patches should be needed.

- `floop` (fdx8loop.cpp): real time is split into whole ticks
  (`Fang_ConfigDefs.fLoop_FixedTickHz` = 60). `FLoop_nPendingTicks` per frame,
  `floop_BeginTick()` sets `FLoop_*` step values to one tick and advances the
  totals, `floop_EndTicks()` restores the frame's real time for drawing and
  per-frame systems (audio, file). Hitches catch up at most 8 ticks;
  `floop_Reset()`/single step simulate exactly one. `_GameMain` runs work once
  per pending tick, then draws once.
- `FLoop_nTickStamp` counts simulated steps. Queues filled during work and
  cleared by drawing must stamp themselves instead (done: muzzle flashes and
  their lights, Elite Guard beams, sniper laser sights, text via
  `ftext_SaveTickText`/`RestoreTickText`). **Any flicker at high frame rates
  in Smooth mode is probably another such queue** - look for a Draw function
  that zeroes a count filled during work.
- `FVid_nFrameCounter` advances per tick (not per `fvid_Begin`) with the fixed
  tick: game code uses it as the game frame (AI alternate-frame work, verlet
  and liquid once-per-frame guards, damage/collision stamps).
  `FVid_nRenderFrameCounter` counts rendered frames instead, for questions
  about drawing: the mesh drawn stamps (`WasDrawnThisFrame()`) and the
  animation LOD test. Getting that wrong froze every bot (see the
  2026-09-15 run).
- `finterp` (Lib/Fang2/finterp.cpp): with Smooth timing, frames between ticks
  draw world meshes (xfm + bone palette) and cameras blended between the last
  two ticks (the image trails the game by one tick), restored after drawing.
  Teleports (>12 ft, cameras >20 ft or >90 degrees per tick) aren't blended.
  Particles, tracers, HUD and other work-positioned effects still step at
  60 Hz - next candidates if they look choppy.
- `[VIDEO] GAME TIMING` in the settings ini (not shown in any dialog - the
  owner doesn't want players choosing it): 0 Smooth (default), 1 60 Hz (draws
  once per tick - the safe fallback), 2 Variable step (old, kept only for
  comparison). The frame rate cap still applies in Smooth.
- The earlier lift fix (ground probe floored at the 60 Hz distance) stays for
  Variable step; with the fixed tick it is always the 60 Hz distance anyway.

## Retail mode and dev features (2026-09-14, untested in game)

- `gameloop_EnterRetailMode()` from the boot menu's Retail Mode / `play`:
  `Gameloop_bRetailMode` ignores the shell's player invincibility, AI debug,
  entity info, bounds, safe area and servo levels; debug info, FPS/perf
  readouts and script monitors are off (a script error used to pause the game
  behind a monitor). `Fang_bDevOverlays` (engine) silences
  `ftext_DebugPrintf`, fdraw dev shapes and fperf.
- Windows used port 0 - the player's own pad and keyboard - as the *debug
  controller*, so in any mode holding both fire buttons for half a second
  made the AI blind/deaf/dumb, secondary fire toggled script monitors,
  quick-select paged perf readouts and melee 2 toggled a headlight. Debug
  features now read `GAMEPAD_NULL_DEBUG_PORT`, an always-idle sample row.
- Retail mode skips dev cheats: Glitch's white-button (C) weapon upgrade, the
  level-win sequence (secondary, primary, action, jump, both weapon switches
  - `FANG_ENABLE_DEV_FEATURES` is on in our build), the unlock-all launch code.
- Pause screen: its layout was scaled uniformly by `HalfRes.x` (4:3 only), so
  at 16:9 the frame was cropped and the cursor box drifted off the items
  (ftext places them by screen height). y now spans the height.
- Retail's level table also gives work/draw functions to levels the source
  leaves empty (RAT race, Wasteland Chase, Ruins 1, Invasion, Race to the
  Rocket) and none to Space Dock (source: CSpaceDock) - retail-only
  mini-game logic we don't have; noted, not blocking.

## PC front end: launcher, typing, mouse, key prompts (2026-09-14, untested in game)

Owner: the shell exposed too much (Xbox/GameCube emulation, game timing);
type profile names; a mouse pointer in menus; prompts should name the
keyboard key ("if A is jump and it's Space on keyboard, say Space").

- **Launcher** (`App/ma/win/LauncherDlg`): `ma_win.exe` with no arguments now
  shows a small player launcher - Play, Video Settings, Keyboard & Mouse,
  Exit - and hides the dev shell (`Mawin_bPlayerMode`). The master file is
  found beside the exe, in `assets\`, `data\` or `..\..\assets\`. Player mode
  forces Xbox data, audio on, FPS readout off, retail mode. The Video dialog
  in player mode hides the renderer choice and HW T&L suffixes.
  `ma_win.exe dev` gives the old shell; `play` still skips straight into the
  game.
- **Typing names**: on the profile name screen letters, digits, punctuation
  and space type directly (`fkbm_UseTextEntry`, WM_CHAR), Backspace deletes,
  Enter finishes; those keys stop acting as pad buttons while the field has
  focus. Arrows/Escape and the on-screen keyboard still work.
- **Mouse pointer** (`App/ma/menumouse`, fkbm pointer API, arrow drawn last by
  ftext): menus register click targets while drawing and read them in work.
  - Front end and in-game option screens (wpr_system, reworked 2026-09-15
    after the owner found main menu entries that didn't highlight): hovering
    a row selects it, right click is Back, the A/B/X/Y prompts are clickable.
    Clicking a menu row accepts; clicking a settings row (sound, advanced,
    multiplayer type/edit/rules) only selects it. Rows come from
    `_aWprMouseLists` (each list screen's first text element and count);
    everything else registers itself while drawing: main menu meshes (by
    bounding box), the profile list, storage location name, level pictures
    (centre plays, sides step), the join screen's port 0 section, "< value >"
    selectors (left half steps left, right half right), tick bars (click sets
    the level), drawutils arrows. Steps are delivered one per tick through
    `_CheckLeftRightAxis`/`_CheckUpDownAxis`, so screens' own logic runs.
    Mouse input counts for controller port 0 only; a click on nothing accepts
    only where no Back is offered; overlapping targets go to the nearer
    centre. Look for: mesh bounds too big/small on the main menu, sliders
    landing a tick off, rows that still don't highlight.
  - Main menu (PC only): a "Quit Game" entry below Multiplayer, drawn as text
    (no mesh exists); quits via `gameloop_ScheduleExit` and the launcher closes.
  - Pause screen (CMenuMgr): hover/click on items reachable from the current
    one; pointer converted with the pause window transform (y spans height).
    The flashing page shoulder buttons are clickable
    (`CMenuMgr::m_pFcnPointerButtons`).
  - Message boxes: click A/B/Y prompts, right click cancels. Modal: a click
    is consumed (`fkbm_ConsumeMenuClicks`) so the menu behind can't act on it.
  - Language select: entries hover/click. Startup options: question selects,
    answer toggles, Accept accepts. Logos, attract demo, level complete: any
    left click continues (`fkbm_UseClickAsAccept`).
  - Windows' cursor shows only over a windowed game with no capture and no
    pointer.
- **Key prompts** (`App/ma/buttonprompts`): while the keyboard/mouse was used
  more recently than a controller (`fkbm_IsKeyboardLastUsed`; a pad input
  crossing halfway or an XInput pad connecting selects the controller) prompts
  name keys:
  - Phrase tables are watched after loading and every "Press A / the Y Button
    / START ..." phrase is pointed at a rewritten copy each frame ("Press E to
    use switch", "Press Space to continue", "Press Enter to join"); English
    patterns only. Gameplay phrases use keys valid in both binding sets where
    possible (Space works for A in and out of menus).
  - Icons replaced by key names (gold text): wrapper button overlays, message
    boxes, pause A/Back legend (Esc also leaves pause, so it stands for Start)
    and the flashing page shoulders (Q/E), barter Purchase/No thanks
    (Space/Q), "Hold To Exit Bot" (G), startup options Accept.
  - Look for: key names overlapping labels or running off the left edge (the
    barter prompts sit at the far left), fonts missing glyphs for `[ ] ; '`,
    and prompts flipping when a controller rests with a drifting stick.
  - Split screen: phrases are global, so other players' prompts follow player
    one's device.
- **PC wording** (`App/ma/pctext`): Xbox-only retail strings are swapped as
  text tables load - the save screen's "Xbox console." -> "PC.", "Your Xbox
  doesn't have enough" -> "Your PC ...", dashboard buttons -> "Quit Game"
  (they quit on PC), "hard disk" -> "Hard Disk", "Memory Unit:" ->
  "Location:", the in-level save message -> "Saving your progress. Do not
  turn off your PC." Exact English matches only; extend the table for more.

## Owner test run 2026-09-15 (first run of the fixed tick and of shadows)

Shadows work and "look great and crisp at 4096". The rest of that run:

- **Bots stood still and glided** - the first real test of the fixed tick.
  `FVid_nFrameCounter` counts ticks and advances in `floop_BeginTick`, i.e.
  during work, so `CFMeshInst::WasDrawnThisFrame()` was false while bots ran
  `ComputeMtxPalette( TRUE )`, which then posed them at rest (its offscreen
  shortcut) while their transforms kept moving. `FVid_nRenderFrameCounter`
  now counts rendered frames (fvid_Begin) and the drawn-this-frame tests and
  the animation LOD test use it; game logic keeps the tick counter. **Any
  other "once per frame" engine state that is really per drawn frame is a
  candidate for the same bug.**
- **No projectile trails from the starting weapon** - expected to be the same
  bug: a weapon fires from its mesh's fire bone (`m_pFireMtx_WS` points into
  the bone palette), so at-rest bones aimed the shot from the wrong place.
  Confirm tracers are back; if not, look at the texture stage flags left
  projected by the per-pixel spot pass (fdx8sh, see Shadows below).
- **Main menu highlight was a sliver behind the text** -
  `wpr_drawutils_DrawMesh_WithRot` had the resolution multiplier commented
  out, so rotated meshes (the highlight, the multiplayer team boxes) stayed
  640x480-sized while everything else scaled. Fixed.
- **"Quit Game" looked out of place** - the other entries are one mesh per
  word. It is now drawn through a text area laid into the rect that mesh row
  occupies (a text area sizes its letters from its height), in the entries'
  gold, so it matches at any resolution and the highlight fits it.
- **Jumping on the opening elevator sent it back up for good** - a lift
  reverses when a bot that is not stuck to it is under it, and jumping
  detaches the rider. `CBot::IsRidingEntity()` now counts a bot as riding for
  two seconds after it lets go. If a lift still reverses (an NPC wandering
  under it), the level script may not send it down again - if that happens,
  the next step is a recovery in CDoorEntity (resume once nothing is in the
  way) rather than trusting the script.
## Shadows (2026-09-15, untested in game)

Owner: no shadows at any shadow resolution. The shadow (and per-pixel spot
light) vertex shaders put the distance along the light into `oTn.w` and rely
on the rasterizer dividing by it - the Xbox always did that for vertex shader
texture coordinates (the texkill coordinates set `oT.w = 1` for exactly that
reason). PC Direct3D divides only in stages flagged
`D3DTTFF_PROJECTED`, so every lookup landed in the black border: no shadow
ever drawn. `fshadow_SetupShadowPass` now flags the shadow map stages
`COUNT4|PROJECTED` (reset in `fshadow_EndShadowRender`), and the per-pixel
spot texture stage likewise (reset where fdx8sh restores clamping). Check:
shadows under Glitch and bots, spot light pools (which may also appear for
the first time - they used the same projection), no shadow smears on the
HUD or menus (a stage left projected would do that). If shadows are still
missing, next suspects: the R5G6B5 render targets, `D3DCMP_EQUAL` depth
matching between passes, the shadow render target callback.

Shadow detail (owner asked for 2048 and 4096): Video Settings "Shadows" now
goes Xbox (256) / High (512) / Very high (1024) / Ultra (2048) / Extreme
(4096) - the size of the three high-priority maps; the eight lower-priority
maps are half that. Scale 16 costs roughly 200 MB of video memory (R5G6B5
colour + 16-bit depth). The scale steps down to fit the card's largest
texture, and a map that can't be created (out of video memory) now leaves
fewer shadow maps instead of crashing (`_nShadowBuffersCreated`; the log
says which). Check: the log line
`fshadow_CreateShadowBuffers(): shadow maps 4096x4096 and 2048x2048`, frame
rate at Extreme, and whether distant shadows shimmer (the maps have no
mipmaps, so a big map seen small can sparkle - if so, a lower setting or a
mip/blur pass for far shadows).

Also in the 2026-09-14 log: two `[ FSTORAGE ] Error 173: _wfopen() failed`
lines just before the level loaded (reading a profile that couldn't be
opened); the message now names the file and errno - check whether saves
still work.

## Owner test run 2026-09-15, second report (mines, elevator 2)

Screenshots from that run show tracers back and bots posed mid-stride, so
the render-frame-counter fix above did cover both; the menu highlight now
wraps the words.

- **Hard crash partway through the mines.** `crash.log` was inside
  `amx_Callback`, and the log's last line was `xedm_vats.sma`: retail's
  scripts call natives this source never registered, and the interpreter
  called through the null address. `port/xbevocab/scriptnatives.pl` reads
  every compiled script in the master file and lists them - there were ten:
  `Console_Enable` (the crash), `Checkpoint_Save2`, `Bot_IsPosessed`,
  `Bot_IsRecruited`, `Bot_Recruit`, `Audio_Play2DSoundEx`,
  `Misc_GetDifficulty`, `Misc_GetValue`, `Misc_SetValue` and `FX_StompRing`.
  All ten are implemented (`CMAST_PCPort` in MAScriptTypes.cpp); the
  argument lists are read from how the game must use them, and each one
  checks what it gets. Two safety nets so this can never be a crash again:
  `amx_Callback` reports a missing native once and returns 0, and every
  script says at load which of its natives nothing registers.
- **Shadows appeared a few steps ahead of the player.** Video settings now
  have a "Shadow distance" box - Xbox (40 ft), Far (60), Very far (80),
  Extreme (120) - scaling every distance in `fshadow_ModuleStartup`
  ([VIDEO] SHADOW DISTANCE SCALE, percent). Two latent bugs had to go
  first: the shadow buffers were handed out in visibility order (a distant
  caster could take the buffer, and the largest map, from one at the
  player's feet - they are now taken nearest first), and neither
  `aShadowLOD` nor `pShadowLights` was bounded (a busy scene at 3x would
  have run off the end; the round LOD shadows also stop at 16 because each
  one is another pass over the world geometry).
- **Loading screen was just text.** The movie is `load620x340.bik` in this
  source and `xb_Loading.bik` in retail - the same 620x340 clip, renamed.
- **No music on the level complete screen.** The level's music dies with
  the level, and the wrappers' track is only loaded when the real front end
  loads. Retail's level complete reads the same `music` table out of
  `wrappers$` (MA_Theme): `wpr_system_StartWrapperMusic/WrapperMusicWork/
  StopWrapperMusic` do that for any screen, and the level complete screen
  now plays it and stops it on the way out.
- **"Quit Game" was not aligned with the words above it.** It started at the
  left edge of the row's bounding box, which is where the highlight starts;
  the word meshes inset their word by about a row height, so the text does
  the same now.
- **"The same music every mission".** In-mission music is script driven
  (`Music_Play`), and the run's log does change tracks: mines 1 alternates
  `Mil_Action1` and `L02_Rager`, mines 2 starts `sed_mines` (its
  `streaming_audio` entry, flagged `sfx`) and swaps to `Mil_Action1` for the
  fight. Both mines levels use the same Mil combat track, which may be all
  the owner heard. What is worth watching next run: music and the level
  ambience share one stream slot, so a script's `Music_Stop` leaves silence
  until something else plays (mines 2 does exactly that after the pipe
  fight). If retail keeps the ambience under the music there, the fix is a
  second slot rather than a change to the tables. Retail level CSVs also
  carry a `preopen_streams` table this source has no code for - it looks
  like a preload list (streams the level will use), not a playlist.

### The rest of that log (2026-09-15, untested in game)

The same log said a lot more than the owner asked about, and three of
them were the game throwing its own data away:

- **Unknown commands are level data being ignored.** Retail's levels set
  entity properties this source never had, and every one is a line the
  level wrote and the game dropped.
  `port/xbevocab/entityprops.pl <mst> <src>` now lists them for the whole
  game (8412 entity property blocks, 320 distinct properties - the blocks
  are 4-byte aligned and their `nBytesInFile` stops short of their
  strings, which is what makes them findable). Wired up so far:
  `noliftblockchecking` (the level 1 elevators - see above),
  `setdamageable` (the elevator grunts are meant to be invincible),
  `disablevelocityimpulses` (Hosed and Screwed aren't shoved off their
  scripted walk), `AI_WEAPONACCURACY` / `AI_WEAPONBURSTCOUNT` /
  `AI_WEAPONBURSTDELAY` (150 uses, all grunts, whose firing was on class
  defaults; retail's accuracy is a percentage, the source's is a unit
  float), `CanBeRecruitedWithoutDataPort`, `IsTargetable`. The tool's
  remaining list is either data typos (`armorpofile`, `armormoifier`,
  `triggmode`), prefix matches it can't see (`goodie1`, `include`),
  `caneliminateonlessersystems` (a hint for weaker hardware), or one-offs
  whose meaning isn't clear enough to guess: `disablelight`,
  `disablespotlight`, `noemp`, `ai_avoid`, `ai_attackmelee_rad`,
  `beep_sound`, `sci_friends_in_need_scan_dist`, `xa_spawn_delay_min`,
  `xa_alarmnet_max_num_turnons`, `dropfreq` (49 uses, on water).
- **Impact marks going missing.** 75 "No free vertices and couldn't
  reclaim any" and 26 "Failed to create decal segment": the decal vertex
  pool hands out runs of whole blocks, and `_ReclaimVertices()` freed one
  decal and gave up when the run still didn't line up. It now keeps
  taking the oldest until it does.
- **Sounds dropped.** "CFAudioEmitter::Create3D() failed" is the pool of
  80 emitters (game.cpp) running dry - the sound is simply not played.
  Nothing said what was holding them, so the pool now reports itself when
  it runs dry: counts by state, and a count per wave name. One wave
  filling the list is a leak; a spread is a loud level. **Read those
  lines on the next run before changing the limit.**
- `debrisshakespersec` is a range in retail data (0.5 to 2 in
  mn_rocks.csv), which the source read as one value and threw out - the
  rocks were shaking at the default five times a second.
- Left as retail's own noise: `AI_ATTACKWHO "!PLAYER"` (singular, on
  shooty3), `AI_RACE "good"`, and a stray `goodie1 = goodiebag=1, one`
  line next to the real one. Retail's parsers reject those too.

### Log sweep, second pass (2026-09-16, untested in game)

Every distinct error in both logs was chased to a cause. Fixed:

- **Script native argument counts.** `scriptnatives.pl` now decodes all
  200 compiled scripts (compact encoding) and checks the argument count
  at all 11706 native calls against `SCRIPT_CHECK_NUM_PARAMS` - which
  only prints, so a mismatch runs the native with the wrong arguments.
  Four turned up: `Bot_LoadTalk` (retail passes 5; the two this source
  reads match every call, the rest have no counterpart, both forms
  accepted now), and three of my own guesses from the natives fix:
  `Misc_GetValue()` / `Misc_SetValue(n)` take no key (one value, reset
  per level, saved in checkpoints - the arena script uses it as a state
  flag), `Bot_Recruit(hRecruiter, hBot)`, and `Checkpoint_Save2(hSphere)`
  (the sphere `checkpoint_Save` always accepted for where buddies go on a
  restore). The checker now reports nothing.
- **The Toaster (flamethrower) had no sound at all.** Its system init ran
  in the boot array, before any bank loads, and sound groups resolve
  their sounds once when registered - firing, empty and clip sounds all
  stayed silent for the session. Now in the localized array with the
  other weapons.
- `tedm_rust.tga.tga`: a mines 2 liquid names its texture with the
  extension; fresload no longer doubles an extension.
- Collision impact buffer 250 -> 1000 (it overflowed in the mines,
  dropping collision results).
- Quieter log: sound groups' deliberate `None`, levels without an intro
  movie, two cutscene messages missing newlines.

Chased and left, because retail's data or code does the same (details in
the commit): default door sounds (`SOM_M*`, in a bank the droid levels
don't load - retail's defaults are identical), switch sounds `Door
Locked`/`Door Chip` (in no retail bank), explosions `rocket`/`Geode`/
`FieryImpulseBlast2` (defined nowhere), duplicate `laserl3` decal,
missing speech lines (in banks those levels' retail CSVs don't list, or
nowhere), `gp_1battery` and `tfa1sawstr4` (not in retail), the
`BotDie`/`Tripwire` event lookups before a level's event table exists
(harmless), liquid meshes' `dropfreq` (this engine's waterfalls have no
drops), and the camera's near/far plane lookups in the wrapper world.

**Tooling trap:** the master file's directory is a table - entry count
at +12, 36-byte records (name[20], offset, size, x, crc) from +108.
Finding a file by searching for its name missed 1869 of 7622 entries
(any whose previous record ends in a printable byte); `csvdump.pl` reads
the table now. `scriptnatives.pl` and `entityprops.pl` never depended on
it.

## Owner test run 2026-09-19, second report (all of level 2, crash loading 3)

Played mines 2 through on OpenAL and crashed on the level 3 load screen.

- **Crash (fixed).** Level 3's barter init failed and its cleanup faulted.
  Two separate faults, both fixed:
  1. *Why init failed:* retail's `BarterItems.csv` ends its
     `Generic_Bot_Talks` table with `"BD_NOTHING", "NOSOUPFORYOU", 0,
     "slim_look_and_shake", 0`. This source has 14 Shady states and no
     `NOSOUPFORYOU` (a silent line with Slim shaking his head - a sale Shady
     turns down), so `CBarterResponse::Init` refused the row and
     `CreateResponseArrayFromTable` threw the **whole table** away, failing
     every barter level. It now skips a row it cannot read and keeps the
     rest, like the rest of the port's handling of retail data. Adding the
     state instead would mean inventing FSM behaviour (Shady is a real state
     machine with per-state callbacks and chain tables), so the line simply
     never plays.
  2. *Why cleanup crashed:* `_InitBarterLevel`'s error path calls
     `bartersystem_UninitLevel()`, which deletes whatever the four statics
     point at - but the failure happens before any of them is allocated.
     `_pBoxMeshEntity` held `0x3F800000`, which is `1.0f`: **a float, not a
     pointer**. `bartersystem_InitLevel()` clears it a few lines earlier, so
     something scribbled over it during this init. Unexplained; the four are
     now also cleared at the top of `_InitBarterLevel`, so its error path can
     only free what it allocated. **If another static in that file turns up
     holding nonsense, this is the thread to pull.**
- Pinning the faulting instruction from an assembly listing worked again
  here: `bartersystem_UninitLevel+0x26` is `test BYTE PTR [ecx+344]`, and
  `0x3F800158 - 0x158` gives the pointer's value. Worth repeating for any
  release-build crash (`cl /FAcs`, match the crash address).
- Owner also reported, still open: glass not drawn from some angles (a
  translucency cull/sort suspect - needs the level and two screenshots, one
  good angle one bad); one object receiving no shadow; and wants
  self-shadowing plus true dynamic lights casting shadows. The last two are
  remaster work by the owner's own split, to be kept out of metal-arms-pc and
  worth a prototype only after the port's list is done.

## Menu art (2026-09-19)

The whole main menu is one texture, `tehmalogo$.tga` - 512x512 DXT3,
containing the logo, "Campaign", "MultiPlayer" and an unused "Game Demos"
in the same lettering. `main_menu$` gives the three meshes that use it
(`gfh_logo01` logo, `gfh_logo02` Campaign, `gfh_logo03` MultiPlayer);
`gfh_logo05` is the selection highlight. There is no `gfh_logo04`, so
"Game Demos" has art but no mesh - retail cut the entry and left the word.

Word regions in the texture (x0,y0,x1,y1): Campaign 98,190-385,243;
MultiPlayer 47,264-403,317; Game Demos 48,335-430,377. Everything below
y=377 is fully transparent - room for a fourth word at the same size.

`port\xbevocab\texdump.py` dumps any retail texture to PNG
(`texdump.py <mst> <name>...`, `--list [substring]`); it decodes the DX8
formats in ftex.h, including DXT1/3/5.

The PC port's "Quit Game" row is drawn as text because it has no mesh (see
`_MainMenu_DrawOrtho`), which is why it looks out of place.

`port\menuart\quitword.py` builds that row's art from the sheet's own
letters and writes a new sheet: "Game" lifts out whole, u/i/t come from
"MultiPlayer", and the one glyph the game has nowhere - a capital Q - is
built from C's bowl closed with D's right side (same cap height and oblique,
so bar ends and corners line up) plus the bottom bar's finished terminal
turned 40 degrees for the tail. Generated art was tried first and read as
lower resolution beside the real lettering; this carries retail's own
outline, gradient and shadow. It lands in the empty lower half at the same
left margin and size, leaving every retail pixel untouched.

**Wired up (2026-09-20, untested in game).** `quitword.py` also writes
`data\quitword.tga` (staged beside the exe by the post-build): the region
of the sheet the "MultiPlayer" mesh samples - its UV rect, U 4-442 /
V 256-319 - with our word laid 130 texels lower, where that word sits.
`_MainMenu_DrawOrtho` draws it as a quad over that row's own rectangle
(`_WprMesh_GetOrthoRect`, the mesh's bounding box), so it lands exactly
where a mesh for this entry would have. Retail data is untouched and the
row falls back to the old text when the file is missing or unreadable.

**Confirmed in game 2026-09-20.** Two things cost a run each and are worth
remembering for any other 2D drawing added to these screens:

- `fdraw_PrimList` opens with `FASSERT( frenderer_GetActive() ==
  FRENDERER_DRAW )`. The menu rows are meshes, so the mesh renderer is
  active there, and a Release build drops the assert - the call drew
  nothing and said nothing. Push `FRENDERER_DRAW` around any fdraw work
  in a screen that also draws meshes.
- The ortho viewport is the supersampled render target, so the rectangles
  `_WprMesh_GetOrthoRect` returns are render-target pixels - at render
  scale 2 they are twice the screen's, which looks off-screen until you
  account for it.

Still unchecked: that the row lines up at other resolutions and render
scales (the rect scales with `fScaleMultiplier`).

## Sound output: OpenAL Soft (2026-09-19, untested in game)

The launcher has **Sound Settings...** (the dev shell: **Sound...**), saved as
`[AUDIO] OUTPUT` in `ma_win.ini`: Automatic (default), Stereo speakers,
Headphones (3D audio, HRTF), 5.1 surround, 7.1 surround, and Classic
(DirectSound), which is [gone since](#step-4d). It applies when the game
starts; the audio system opens its device in game init.

- **Library.** OpenAL Soft 1.25.2, unmodified, in `port\openal\` (headers,
  32-bit `soft_oal.dll`, licences, hashes in its README); the post-build step
  copies the DLL beside the exe. `fdx8openal.cpp` loads it at run time and
  opens the default device in the chosen mode. No DLL, no device, or no
  context: no sound, with a log line saying why (until [4d](#step-4d), DirectSound).
- **Voices** (`fdx8audio.cpp`). Every place that drove DirectSound directly
  now goes through `_Voice*` helpers, one per operation. Volumes stay in
  DirectSound's hundredths of a dB, so sounds are as loud as they were.
  3D sounds are listener-relative sources with no distance model (the Xbox
  rolloff curve is still applied as volume) and Doppler with the speed of
  sound in feet. An unpanned 2D sound plays as a stereo copy on direct channels: front left/right only, past HRTF and
  surround, like the Xbox's front mix bins. A panned 2D sound is placed at
  the angle that matches DirectSound's pan law, with its level made up.
  OpenAL buffers are made the first time a wave plays and freed with its
  bank.
- **Streams** (music, speech, ambience). Decoded into a memory ring, then
  sent to the source as 1024-frame stereo buffers (8 queued, about 0.2 s)
  with the pan applied, on direct channels. They sound as they do through
  DirectSound in every mode, and a pan change is heard within about 0.2 s.
  That matters for the barter bot, whose attract loop re-pans every frame.
- **Xbox parity**, found while doing this:
  - Doppler: the Xbox gave each buffer its emitter's factor, 0 unless
    `SetDopplerFactor()` is called, and only projectiles call it (2.0,
    eproj.cpp). The PC applied 1.0 to every moving sound. The velocity is
    now scaled by the emitter's factor.
  - A 3D sound coming back into range starts where it would have got to,
    as the Xbox does (it used to restart from the top on PC).
  - Destroying a paused sound left its DirectSound buffer and its count in
    the priority limits behind.
- **Log.** `[ FAUDIO ] OpenAL 1.25.2 ... on "<device>": <mode> at <rate> Hz.`
  A second line appears if the device gave a different mode from the one asked
  for.
- **Owner checks:** (1) Automatic: effects, music, speech and menus as
  before, and the log line. (2) Headphones: turn away from a sound source;
  it should move behind you. Menus and music should not change. (3) 5.1 /
  7.1 if you have the speakers. (4) Doppler: things driving past no longer
  bend in pitch; rockets still do.
  (5) The barter bot's attract loop pans as you turn. (6) Pause menu and
  level changes: music and speech pause, resume and stop cleanly.
- **Next (owner's plan): reverb.** EFX on OpenAL, chosen per place by an
  automated pass over each level's geometry (visibility volumes and their
  size via `fworld_GetVolumeContainingPoint` and the volume bounds, mapped to
  EFX presets), fed through an auxiliary effect slot. The per-emitter
  `fReverb` send the Xbox driver carried (never set by the game) is the
  natural hook. None of this is started.

## Owner test run 2026-09-19 (first OpenAL run) - crashed in the liquid system

Sound came up on OpenAL: `OpenAL 1.1 ALSOFT 1.25.2 on "OpenAL Soft":
headphones (HRTF) at 96000 Hz` - Automatic saw the owner's headphones and
turned HRTF on by itself. No audio errors. The run ended a few seconds into
mines 2 in a crash that has nothing to do with sound, in the liquid system.

- **Crash (fixed).** A grenade went off beside a liquid volume:
  `CFLiquidVolume::CheckCollision` spawns its explosion particles at
  `m_pSelf->m_vExt.y`, but `m_pSelf` is the static the *collision callback*
  uses (the lines around it are copied from `CollisionCallback`) and is only
  set in `HandleCollisions()` - which runs from `Work()`, and `Work()` only
  runs for the at most `LV_POOLSIZE` (4) volumes in the active pool. Explode
  next to a liquid that is visible but has never been worked and it reads
  through a NULL pointer. It now uses this volume's own extent, which is
  what every other line of that function does. (Found by matching the crash
  address, `+0x215` reading `0x10C4`, against an assembly listing of the
  file: `[eax+4292]` is `m_vExt.y`.)
- Three more latent bugs in the same file, fixed while there: the procedural
  branch of `CFLiquidSystem::Work` wrote `m_Active[nActive++]` with no bounds
  check (a fifth drawn procedural liquid writes past the end of the global);
  the once-a-frame guard stamped `m_LiquidVolumes[i]` while working
  `m_Active[i]`, so it worked some volumes twice a frame and skipped others;
  and `CreateLiquidVolume`/`CreateLiquidMesh` never checked
  `LSYS_MAX_VOLUMES` (every caller already handles NULL) and counted a
  volume even if `fnew` returned nothing.
- **Sound emitter pool ran dry** (`all 80 emitters are in use`, the report
  asked for below). The spread is a loud room, not a leak: 26 burning debris
  (`SEDsmburn`, the debris burn groups), plus clatter and damage lines.
  `uMaxEmitters = 80` is shared engine code, so the Xbox ran out in the same
  places; the extra sounds simply don't play. Nothing to fix.
- Still untested because the run ended: everything in the OpenAL section's
  owner checks below except that Automatic picks HRTF.

## Done but NOT yet seen in game (check on the next run)

Look at `build\Release\ma_win.log` and play level 1:

1. **Sound effects** - the audio driver used to fail to install
   (`xbadpcm.acm` missing) so the game was silent apart from movies. Now
   decoded in-engine. Expect no "LoadLibrary() failed" and far fewer
   "Sound 'X' not found" lines; listen for weapons, footsteps, UI.
2. **Music and speech** - `.wvs` streams were unimplemented on Windows; now
   played through OpenAL. Listen for level music and radio/bot dialogue;
   log lines start `[ FAUDIO ]`.
3. **Particles** - all 401 "not the correct version" lines should be gone;
   look for smoke, sparks, muzzle fire, explosion particles.
4. **Debris** - 104 debris-group failures should be gone; destroyed bots
   should throw chunks and limbs.
5. **Weapons** - laser (level 1) visible and firing for Glitch and grunts;
   laser/flamer sounds.
6. **Enemy data fixes** - scout, snarq, sentries, AA gun, predator spread.
7. **Supersampling and render size** - Video dialog "Supersampling: 2x"
   ([VIDEO] RENDER SCALE = 2) draws at twice the mode's width and height
   into an offscreen target and scales it into the back buffer before
   Present (replaces MSAA). The same path handles a windowed mode larger
   than the desktop (now truly rendered at that size and scaled down, not
   clamped) and a borderless window at a mode other than the monitor's
   (scaled, letterboxed if the aspect differs). Log line
   `fvid: rendering at WxH, scaled into a WxH back buffer`. Check: image
   fills the screen, movies, F12 screenshots come out at the render size,
   shadows/reflections intact, alt-tab.
8. **FPS readout** - should now show the real framerate (it read 14 at ~320
   because `CFTimer` overflowed on a 4.49 GHz TSC). Level select / language /
   level-complete screens now hold 60 fps as designed.
9. **Difficulty** - the retail table now loads, so difficulties should differ
   in damage taken/dealt.
10. **Controller via XInput** - both triggers usable at once; rumble on hits
    and explosions; unplug/replug mid-game. Log: `[ FPADIO ] XInput controller`.
11. **Keyboard and mouse** - play with no controller: WASD, mouse look (no
    acceleration, cursor hidden and confined in gameplay, free in menus),
    Mouse1/2 fire, Space jump, E action, Q/G or wheel for weapons, Esc pause.
    (Before the second 2026-09-13 build the menu set was stuck on in
    gameplay - see that section - so only mouse look had really worked.)
    Bindings and sensitivity in `build\Release\controls.ini` (created on first
    run), editable from the shell's new "Keyboard & Mouse..." button (list of
    gameplay and menu actions; Set/Add capture a key, mouse button or wheel;
    Clear; Reset all; sensitivity and invert Y) - applies on the next Run.
    Log: `[ FKBM ]`. Also: mouse aims the Sentinel turret, AA gun and
    possessed sentries; A/D steer the Rat and mouse up/down raises or lowers
    the Rat driver and gunner cameras.
    In menus (front end, pause screen, message boxes, level complete) the keys
    switch to `[MenuBindings]`: arrows/WASD/wheel move, Enter/Space accept,
    Escape/Backspace back (Escape also leaves the pause screen), Q/E change
    pages, X/Y for the X and Y buttons. Check Escape opens and closes the
    pause screen without flicking straight back, and that Escape on a
    "quit?" box cancels. (Escape used to drop straight back to the shell and
    Backspace minimized - dev shortcuts, now off with keyboard play; Alt+F4
    closes the game window.)
12. **Video dialog: anti-aliasing, vertical sync, shadow detail** - the shell's
    Video button now has Anti-aliasing (Off/2x/4x/8x MSAA), Shadows (Xbox 256 px,
    512, 1024, 2048, 4096; stored as `[VIDEO] SHADOW RESOLUTION SCALE`
    1/2/4/8/16 - see the Shadows section) and Vertical
    sync. Log lines `fvid: multisample type N` (2, 4 or 8 when AA is on) and
    `fshadow_CreateShadowBuffers(): shadow maps ...`. With AA on, check F12
    screenshots still save and edges look smoothed.
13. **Movies scaled to fit** - cutscenes and the attract movie used to sit
    unscaled in the middle of the screen; they now fill the height with the
    movie's aspect ratio, and must still play with AA on.
14. **Widescreen field of view** - at 16:9 the game used to keep the 4:3
    horizontal FOV and crop the top and bottom (Xbox behaviour on a wide
    screen). Full screen views wider than 4:3 now keep the 4:3 vertical view
    and widen horizontally (Hor+). Video dialog check box "Widescreen: wider
    view (Hor+)", ini `[VIDEO] WIDESCREEN HOR PLUS`. Check aiming, the sniper
    scope zoom and split screen (unchanged).
    2D at 16:9 is untouched: letters keep their shape (ftext sizes them in
    pixels from the text area's height) but text areas are placed by
    fractions of the width, and HUD graphics keep their shape but are sized
    from the width, so they grow ~33% relative to 4:3. Check whether HUD text
    still sits inside its boxes.
15. **Windowed vsync and borderless window** - windowed mode was always
    vsynced (D3D9 reads the old DX8 interval 0 as "wait for vsync"); it now
    follows the Vertical sync box, so FPS in a window should go above the
    refresh rate with it off. "Borderless if windowed" (untick Fullscreen)
    covers the monitor with a frameless window; the selected mode is scaled to
    fit it (pick the monitor's own resolution for 1:1); log line
    `[ FWINDOW ] Borderless window of WxH`. Check alt-tab in and out.
16. **Alt-tab from exclusive fullscreen** - the engine used to swallow
    WM_ACTIVATEAPP(FALSE) (a multimonitor debugging trick), so D3D never
    minimized and alt-tab trapped you in the game; now only under a debugger.
    Alt-tab (and UAC or Ctrl+Alt+Del) loses the device and runs the reset
    path, which would have crashed on the shared shadow depth surface - fixed
    but never exercised. Exercised and [fixed](#full-screen-reset) since.
    Losing focus during normal single-player play now opens the pause screen.
17. **Frame rate cap** - the shell never set `bGovernFrameRate`, so whether
    gameplay was held to 60 fps depended on stack garbage; it is now off,
    and Video dialog "Frame rate cap" ([VIDEO] FRAME RATE CAP: 0 = unlimited,
    30/60/120/144/165/240) limits gameplay instead. Screens that govern to
    60 themselves (language select, level complete, pick level) still do.
    The wait used to spin a CPU core; it now sleeps (1 ms timer resolution)
    and spins only the last 2 ms. Check the FPS readout against each cap.
18. **Saving profiles** - never exercised on PC so far (no profile files
    exist yet). Profiles now go to `build\Release\saves\profile-<name>`
    (they used to land in whatever the current directory was; any found
    there are moved over on start). Creating one used to fill the file from
    a 260-byte stack buffer; now zeros. Names with characters Windows
    rejects are escaped as %XXXX. Log: `[ FSTORAGE ] Profiles are saved in`.
    Create a profile, save, quit, reload it.
19. **`ma_win.exe play`** - like `autorun` (runs with the saved video mode,
    shell minimized, closes when the game exits) but picks the boot menu's
    retail branch, i.e. language select and the real front end, instead of
    Development Mode. Useful as a desktop shortcut.
20. **Anisotropic filtering** - Video dialog "Textures": Trilinear (Xbox,
    default) or 2/4/8/16x anisotropic ([VIDEO] ANISOTROPY). The shim turns
    every bilinear minification filter into anisotropic. Log line
    `fvid: anisotropic filtering Nx`. Check floors and walls at grazing
    angles, and that shadows and water look unchanged.
21. **Brightness** - Video dialog "Brightness" -3..+3 ([VIDEO] BRIGHTNESS)
    drives the engine's existing but never-called fvid_SetGamma ramp
    (0.5 +/- 0.08 per step). Exclusive fullscreen only (D3D9 ignores gamma
    ramps in a window); reapplied after a device reset. Log: `fvid: gamma`.

Samples decoded with the engine's ADPCM layout: see `xbadpcm2wav.pl`.

## Fog (2026-09-21, confirmed in mines 1)

Owner's screenshot, 2026-09-21: distant rock and the tunnel mouth fade into
the grey-green haze, near rock keeps its colour, sky, Glitch and HUD are
untouched. Log: `fvid: back buffer has destination alpha.` Still to see:
mines 3's height-banded blue fog, glowing parts staying unfogged, and
anything that newly appears (PassThru_VAlpha).

The PC build never had fog: `fsh_Fog_Enable` in fdx8sh.cpp was hard-wired
off since the leaked source. 52 retail levels set a `Fog` table (level CSV:
RGB, density, near/far depth, min/max height; mines 2 is one of the few
without). Now on. How it works and what was wrong is in the comment in
`fsh_Fog_Enable` and in commit 94c6653; in short, destination-alpha fog
needed an A8R8G8B8 back buffer (was X8R8G8B8) and a fog carrier a PC
ps.1.1 `texcoord` can read (the Xbox read q as alpha; PC gives alpha 1),
and the PC shader copies had lost the Xbox's fog clamps and five fog
multiplies. The shader validator passes all 122 shaders
through the D3D9 runtime - use it after any shader edit.

**Owner to check:**
- The log line `fvid: back buffer has destination alpha.` (if it says
  "has no", fog stays off by design).
- Mines 1: a grey-green haze (71,79,65) thickening to density 0.8 by
  350 ft. Mines 3: dark blue (8,15,47), 250 ft, and only below y=70 -
  full below 30. Compare with the Xbox if footage is handy.
- **What would mean it's wrong:** the whole screen one flat colour
  (dest alpha or carrier broken), fog on the HUD/menus (alpha writes
  leaking), glowing parts fogged (EMask), fog that moves with the camera's
  pitch rather than distance, or a hard edge at the screen sides (the fog
  quad not covering a Hor+ view).
- Characters are probably unfogged, as on the Xbox: skinned meshes read
  the emissive constant's alpha as their fog amount, 0 unless a material
  has an emissive motif.
- Something may **appear** that was invisible before: `PassThru_VAlpha`
  multiplies its alpha by 1 - fog, and with the old carrier that was zero.
- Frame rate with fog on (one full-screen quad - should be nothing).

Not done: the PC and Xbox shader copies differ in about 38 pixel and 38
vertex shaders beyond fog (e.g. the oBase_Add_rbENV_P*D1 lighting, PassThru
and oBase_Add_rbENV_Lit, which also drop the Xbox's translucent fog fade).
Worth a pass for lighting parity - the fxb* sources are what shipped.

## Level 3 from a save, 2026-09-20 (owner's run) - cause found and fixed

"There is a problem with the disc" again on loading the level-3 save. The
log (`ma_win.prev.log` - the owner's next launch only opened and closed, and
that rotates the logs) reads:

    CWeaponBlaster::Create(): Could not find mesh '(null)'.
    CWeaponBlaster::Create(): Could not find bone '(null)' on blaster launcher L3.
    CCollectable::PostPlayerCreationSetup(): Failed to allocate memory for weapon.
    game::_PostWorldLoadGameInit(): CCollectable::PostPlayerCreationSetup() failed.
    launcher_LoadFailure() : There was a load failure, entering the failure screen.

"L3" is loop index 3 - `BlasterMil`, not the player's L3. Retail's
`w_blaster.csv` has only BlasterL1-L3, the Mil variants were cut, their
props stayed zeroed, and one CWeaponBlaster builds all five variants, so no
blaster could be created at all. Mines 3 is where the Scatter Blaster first
appears, and `PostPlayerCreationSetup` pre-builds each weapon the player
could pick up. "Failed to allocate memory" was never memory. Fixed: variants
without a table take BlasterL1's properties. The direct load worked
because no profile meant that path never needed the weapon.

**Owner to check:** load the level-3 save, and play into mines 3 from mines 2
(the hard crash - probably this failure on a path that does not survive
it; send `ma_win.log` + `crash.log` if it still happens). The Scatter
Blaster pickup should work.

**Landmines found by the same sweep** (`port/xbevocab/mapsweep.py`, see
retail-data-audit.md): `w_staff.csv` does not exist in retail, so the first
Elite Guard may fail its weapon (and possibly the level); `snd_light.csv`
does not exist (light bots, no footsteps, non-fatal).

## Mines 3 direct load, 2026-09-20 (dev autorun, owner watching)

`LAST FILE=wedmmines03`, `SKIP LEVEL SELECT=1`, windowed, `ma_win.exe
autorun`; ini restored byte-for-byte afterwards, log kept in the session
scratchpad. **The level loads and plays** (owner confirmed they were in
it). What the log shows:

- **Mines 3's barter shop is dead.** `NOSOUPFORYOU` is now skipped, and then
  all 28 shop items fail `CBarterItem::Init`: "Failed to find item 'EUK
  Laser' in collectables", `EUK Laser 2/3`, `EUK Ripper/Rivet Gun/Rocket/
  Blaster/Tether/Spew` 1-3, `EUK Scope`, `EUK Scope 2`, `Battery 2`..`6`.
  `game.cpp:1773` ignores `bartersystem_InitLevel`'s result, so the level
  carries on without Slim and Shady.
- **Cause: retail's collectable types are a different enum.** Retail's
  name table, decoded from `default.xbe` (file 0x348f28, 72 rows of
  {name VA, type}): 1 Washer, 2 **MegaWasher**, 3 Chip, 4 Pup_Hijump,
  5 Pup_Speed, 6 Pup_Armor, 7 Pup_Weapon, 8 Pup_Energy, 9 Det Pack,
  10 Battery, 11 Mega Health, 12 Secret Chip, 13-15 **goffhead, goffleg,
  gofftorso**, 16-18 Arm Servo L1-L3, **19-41 EUK Laser, EUK Laser 2, EUK
  Laser 3, EUK Ripper.., EUK Rivet Gun.., EUK Rocket.., EUK Blaster.., EUK
  Tether.., EUK Spew.. (1-3 each), EUK Scope, EUK Scope 2**, 42-64 Laser
  L1..Scope L2 (the source's weapon names), 65 Mortar L1, 66 Flamer L1,
  67 Coring Charge, 68 EMP Grenade, 69 Magma Bomb, 70 Cleaner, 71 Wrench,
  72 Recruiter Grenade. The source's table stops at Laser L1.. with none of
  the bold ones. `Battery N` is in no table - retail must parse the number.
- Also: windowed mode opened a 320x200 client area (`rendering at 640x400,
  scaled into a 320x200 back buffer`) - a windowed sizing bug. The new
  offscreen MSAA path worked: `offscreen buffers 640x400, multisample
  type 8`. `wedmmines03`: 460 mesh shapes, 0 accept/0 cast shadows, same
  as mines 2.

## Owner test run 2026-09-20 (mines 2 replayed twice, level 3 not reached)

Owner: level 3 still doesn't load (a save into it gives "problem with the
disc"; replaying mines 2 into it hard-crashes); a black quad follows the
player in one room; glass vanishes from some angles, but only after an
explosion in view; MSAA shows no difference side by side.

- **Quit row crash (fixed) - not the level 3 crash.** Both logs end the
  same way: mines 2 finishes, the wrappers load, crash in
  `_MainMenu_DrawOrtho` -> `fdraw_SetTexture` reading 0x3F400023.
  `ftex_CreateTexture` makes a texture in the current `fres` frame;
  `wpr_system_End()` releases the wrappers' frame on the way into a level;
  the static `CFTexInst` survived it and the second visit to the menu drew
  through freed memory. `wpr_system_End()` now deletes it and resets the
  statics before the release. The owner confirmed these two runs went back
  to the menu after mines 2 and did **not** try level 3 - that crash (and
  the "problem with the disc" on loading a save into level 3) has no
  surviving log; only `ma_win.log` and `.prev.log` are kept.
- **The 1.0f in `_pBoxMeshEntity` (fixed).** Found with `dumpbin /symbols`
  on `BarterSystem.obj`: `_avtxButtonPurchase[4]` ends at .bss 0x360 and
  the barter pointers follow. `_InitUserInterface` coloured vertices
  `[1]..[4]` (a Swingin' Ape off-by-one; the Leave button does `[0]..[3]`),
  so the fifth vertex's colour - four floats of 1.0f - landed on `_pShady`,
  `_pBarterSound`, `_pBoxMeshEntity` and `_apBarterPts[0]`. A successful
  init overwrites all four, and the reset at the top of `_InitBarterLevel`
  covered the failure path, so it was masked, not the current level 3
  failure. Vertex `[0]` had no colour (a transparent corner on the Purchase
  button). A sweep for other constant indices equal to an array's size
  found nothing else.
- **Level 3 still to diagnose.** A save gives the disc screen (a load
  failure handled cleanly) and playing in from mines 2 crashes (the same
  failure on a path that doesn't survive it) - most likely one fault in
  `WEDMmines03`'s load. Fastest capture: `LAST FILE=wedmmines03` and
  `SKIP LEVEL SELECT=1` in `ma_win.ini`, then `ma_win.exe autorun` goes
  straight to `launcher_StartGame( LAUNCHER_FROM_QUICK_SKIP )` for that
  level (restore the ini afterwards).
- **MSAA (fixed).** The log said `multisample type 0` with `UNIT FSAA=0.47`
  in the ini: `RENDER SCALE=2` (and any window whose client area differs
  from the mode) draws the scene offscreen, and that setup cleared the
  multisample type to keep the back buffer plain. AA now moves to the
  offscreen colour/depth pair; since D3D9 can only resolve a multisampled
  surface 1:1, a plain same-size surface takes the resolve and that is what
  `_SwapBuffers` scales down. Check: the log's new `fvid: offscreen buffers
  3840x2160, multisample type N` line, edges with AA on vs off at render
  scale 2, the frame rate cost, and F12 screenshots.
- **Black quad (fix to confirm).** `_BuildShadowMtx` fits the frustum with
  half angle `atan(r/d) * 1.5`; past 90 degrees (light within 0.58 radii
  of the caster's centre) `_LightPerspective`'s `0.5/tan` collapses or
  mirrors and the whole map footprint darkens - a square that moves with
  the caster. A bot carrying its own light has one there permanently. The
  source already rejected a light within 0.1 ft of the centre; now any
  light inside the bounding sphere is rejected, and the first eight are
  logged (`fshadow: light (type N) is X ft from a caster of radius R`). If
  the quad is gone and those lines appear, confirmed. If it persists, try
  `SHADOW DISTANCE SCALE=100` to see whether the port's longer shadow
  distances expose it.
- **Glass (fix to confirm).** The render sort takes one entry per mesh
  material from `nWorld_MaxMeshesPerDraw * 4` = 2000; when empty,
  `_GetDLEntry` returns NULL and the material is silently not drawn. An
  explosion fills a frame, Hor+ puts more of the room in view than the
  Xbox's 4:3, and whatever comes after the pool runs dry is lost. Raised to
  2000 (8000 entries) in `ma_winDlg.cpp`. The log now says once if the pool
  is ever full, and once when a frame first passes the Xbox's 2000 - **that
  second line is what confirms it.** If the glass still vanishes with
  neither line in the log, this was not it; next suspects are a dynamic
  explosion light changing the glass's shader path, or a render state an
  explosion effect leaves behind.
- Also noticed, not fixed: the Xbox scissored each shadow map 2 texels
  inside its edges (`FANG_PLATFORM_XB` in the shadow render callback); the
  PC relies on BORDER addressing instead. D3D9 has scissor rects, so parity
  is available if shadow-edge streaks ever show up.

## The object with no shadow on it (2026-09-20, settled: faithful)

Owner, 2026-09-19: "an object that did not have shadowing cast onto it"
(the octagonal pad in the mines 2 screenshot). Traced how receiving works,
because it is not the same rule for every object:

- World/volume geometry always receives. `frs_AddVolumeMesh` and
  `frs_AddVolumeMeshMaterial` (fRenderSort.cpp) both read
  `if (flags & FMESHINST_FLAG_ACCEPT_SHADOWS || 1)` - Swingin' Ape forced
  the check off there and left the dead test in.
- Everything else - entity meshes, props, anything with its own transform -
  goes through `frs_AddMeshMaterial`, where the same test has no `|| 1`. So
  a non-world object receives a shadow only if the flag is set.
- The flag is authored art data, not a runtime decision: Maya's
  `APE_OB_FLAG_ACCEPT_SHADOWS` (0x1000) becomes `FMESHINST_FLAG_ACCEPT_SHADOWS`
  (0x400000) in `CFWorldShapeMesh::m_nMeshInstFlags` in the compiled world
  file, and the game copies it through (`entity.cpp` MeshInit,
  `meshentity.cpp`). So the Xbox drew exactly the same objects unshadowed.

That gives two possibilities and no way to pick between them by reading:
retail never flagged that pad (so this is faithful), or this port misreads
the flag out of retail's world file (so **nothing** accepts and every prop
in the game is missing shadows). `fworld_CreateGameObjects` now tallies the
mesh shapes per world and logs

    fworld_CreateGameObjects(): 'levelname': N mesh shapes, N accept shadows,
    N cast, N marked no-shadow

**Result (owner's run, 2026-09-20):** `WEDMmines02`: 405 mesh shapes, 0
accept shadows, 0 cast, 0 no-shadow. `wfhu_droid` (the droid-shop wrapper):
168 shapes, 0 accept, **4 cast** - the four bots on that screen. So the field
reads correctly (the one place bots are level shapes, they carry the cast
flag), and retail simply never flagged a single prop in mines 2 to receive
shadows: only world geometry does, on the Xbox as here. The pad is faithful.
Making props receive would be a look change - drop the flag test in
`frs_AddMeshMaterial` the way the volume paths already do - so it belongs
behind an option if the owner wants it, not in the parity build.

## Known remaining issues

- `CDamage::FindDamageProfile` misses `Debris` and `SentinelCannon`: retail
  data quirks, not port bugs (see retail-data-audit.md).
- The named "could not find particle" messages (CBotMiner, CBotSlosh,
  CBotGlitch, CFlamer, CEBotFire, CFXMagmaBomb, CCollectable) should be gone:
  every one of those .fpr files exists in retail and was only rejected by the
  old version check. Confirm on the next run.
- `miner.sfb`/`miner.wvb` are absent from retail data, and the retail XBE has
  no "Miner" bank name string (only "MinerMemorial"), so retail never loaded
  that bank either; CBotMiner's "Could not load sound effect bank" line is
  expected.
- **Framerate independence** (gameplay runs uncapped; the sim clock is QPC).
  Fixed with a 60 Hz reference: AI control averaging and steering-force
  decay, the shop item wobble, the third-person camera's zoom-back after
  wall collisions, the AI group attacker/suspicion expiry, the AA gun flak
  rate while turning, the wall sentry power up/down pitch and the AI
  vertical force release. Per-frame random chances now go through
  `App/ma/framerate60.h`: AI-manned site weapons' defensive fire (15% /
  33% per frame - sentries fired more at high frame rates), bot idle
  animations, vehicle engine sound variance, Rat water splashes and the
  chip-console monitor flicker. Every other `fmath_RandomChance` in App/ma
  was checked and is per event. Light/material colour motifs (fcolor.cpp:
  pulsate, flame, flicker, lightning) took their phase from the render
  frame counter, so they pulsed faster at higher frame rates; they now
  count their own fixed 60 Hz passes. Other `FVid_nFrameCounter` uses in
  the engine are cache keys or streaming/LOD heuristics. Already dt based: cameras (shake, stun,
  animated, cutscene, barter), most HUD and menu code. Physics uses fixed
  steps (Verlet work interval, fphysics subdividing at 1/60 s); landing
  velocity damping is per event.
  Cosmetic leftovers: the tether tighten vibration (alternates sign every frame),
  tether sparkles picked per frame,
  aim-assist velocity averaging over a frame-count window, camera vibration
  picking a random offset per frame. The Release build clamps frames longer
  than 1/15 s.
- **Reverb**: the Xbox driver has a per-emitter I3DL2 room send, but nothing in
  the game calls `SetReverb` and no listener environment is set, so every send
  stays at -10000 mB - the Xbox version effectively has no reverb. Reverb
  through OpenAL's EFX is a quality option, not a parity requirement (see
  the OpenAL section).
- Laser uses port defaults for fields tied to retail's charge/burst rework.
  Its tracer texture is NULL: retail w_laser.csv has no tracer texture slot
  (slots 47-52 are particle defs - L1 "Laser05b", "LsrSmoke5"; L2/L3 add
  "Laser04/07/05a/06a"), and retail's executable no longer carries the
  source's "TFDMLaser02/04" muzzle textures (absent from the data too). If
  laser bolts look like plain untextured quads, candidates that do exist are
  "TFDMshot003" (quad laser tracer) and "TF_1shot_01" (laser slot 2).

## Next work, roughly in order (game-side backlog)

1. Owner test run of the list above; fix what it turns up. Retail front end
   (`ma_win.exe play` or the boot menu's retail branch): see how far it gets
   now - profile creation/saving is untested on PC. Game timing: Smooth vs
   60 Hz - lifts, flicker (queues), camera feel (one tick of lag in Smooth).
2. Game timing follow-ups: particle/tracer interpolation; the framerate60.h
   and dt patches in known issues are now redundant under the fixed tick but
   harmless (still right for Variable step).
3. Controls follow-ups: owner check of the launcher, name typing, mouse
   menus and key prompts (section above); fix per-screen row mapping where
   hover picks the wrong row. An in-game remap screen (the launcher's
   Keyboard & Mouse dialog covers controls.ini). Menus have no keyboard Start
   (`[MenuBindings] Start` is empty) - only matters for the "controller
   unplugged, press START" boxes. The Loader gets mouse look through the bot
   yaw/pitch handlers, the Rat gun is a site weapon, and both Rat cameras
   follow mouse pitch.
4. Video settings live in the shell's Video dialog (AA, supersampling,
   vsync, frame cap, shadows, textures, brightness, Hor+, borderless) - an
   in-game options screen would be the 2003-style next step. Widescreen 2D
   (see item 14) needs screenshots before touching: Hud2 corner groups scale
   from HalfRes.x, but the washer counter mixes that transform with a 3D
   viewport placed in stretched units (CWasherDisplay::SetUL) and ftext
   width fractions, so they must change together.
5. Remaining data issues above.
6. OpenAL: the owner's checks in its section, then EFX reverb from an
   automated per-level room pass (optional: the Xbox used no reverb in
   practice - see known issues).
