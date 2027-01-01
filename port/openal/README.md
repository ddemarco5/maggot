# OpenAL Soft

Audio output for the game: stereo, 5.1/7.1 surround and HRTF for headphones,
with EFX reverb available for later. This is the backend maggot keeps. The
DirectSound path is still there as the fallback and the "Classic" option, until
[piece 4d](../../docs/PORT_PLAN.md#step-4) of the plan removes it.

**We build it ourselves,** in 32-bit and 64-bit, from the unmodified source in
`dep_src/openal-soft-1.25.2`, beside the repository. Run this once, before configuring the game:

```powershell
cmake -P port/openal/build.cmake
```

It installs the headers, the library and the DLL in `shared_libs/x86` and `shared_libs/x64`, and the
game's build finds them with `find_package(OpenAL)`. That also looks in the usual places, and in
`CMAKE_PREFIX_PATH` first, so another build of OpenAL Soft can be used instead. This folder only has the
script and the licences.

| | |
|---|---|
| Version | 1.25.2 (2026-05-12), the latest stable release on 2026-12-31 |
| Source | https://github.com/kcat/openal-soft/releases/tag/1.25.2 |
| Compiler | The v143 build tools. 1.25.2 doesn't compile with v145: `alc.cpp` takes the address of `std::unique_ptr`'s `operator*`, which v145 rejects |
| Licence | LGPL 2 (`COPYING`); pffft (`LICENSE-pffft`) |

- **Settings:** it can play through WASAPI, DirectSound and WinMM, or write to a file. The official DLL
  can do that too, and also use JACK, which ours leaves out. The HRTF data is inside, and it needs no
  Visual C++ runtime.
- **A newer version:** put its source in `dep_src`, and run the script with `-D SOURCE_DIR=<folder>`
  before the `-P`. Try `-D TOOLSET=v145` too. Use normal releases, not the rolling pre-releases.

The game still loads the DLL at run time (`LoadLibrary("soft_oal.dll")` in
`Lib/Fang2/dx/fdx8openal.cpp`), so a missing DLL falls back to DirectSound instead of stopping the
game, and a player can drop in a newer OpenAL Soft build.

The build copies `OpenAL32.dll` beside the game as `soft_oal.dll`. That name is deliberate: an
installed OpenAL router (Creative's, for one) could otherwise hand us a driver
without the ALC_SOFT_output_mode / HRTF / direct-channel extensions this port
relies on.
