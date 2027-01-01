# maggot

A fork of [metal-arms-pc](https://github.com/RangerXT/metal-arms-pc), the
unofficial PC port of *Metal Arms: Glitch in the System* (Swingin' Ape
Studios, 2003), which is built from the game's original source code as released
on the Internet Archive.

metal-arms-pc aims to be a faithful "hypothetical 2003 PC port" and puts off
64-bit and Vulkan to a separate, later project. maggot drops that constraint.
Its goals are to:

- **Divest from the legacy backend**: stop depending on the 2003-era DirectX
  stack the engine was written for.
- **Build with CMake**, set up for cross-platform builds.
- **Remove the 32-bit dependency**, so the game compiles and runs as a 64-bit
  program.
- **Grow our own engine, Canine**: parts of the original Fang2 engine that need
  more than a simple change are rewritten in Canine, module by module. The game
  keeps using Fang2 for everything else. Game code stays separate, in `App/ma/`.

## Roadmap

The first five steps, in this order:

| # | Step | State |
|---|---|---|
| 1 | Set up CMake and compile successfully with it | Done |
| 2 | Compile as 64-bit | Done |
| 3 | Move the script VM to Pawn | Done |
| 4 | Build OpenAL and FFmpeg ourselves for 32-bit and 64-bit, and play the movies with FFmpeg | Done |
| 5 | Replace the rendering backend with Vulkan | Not started |

[`docs/PORT_PLAN.md`](docs/PORT_PLAN.md) has what each step involves, what is
known to be in the way, and what counts as done, along with the rules for
Canine. For now Canine is a drop-in replacement. Modernising its
interfaces, removing the old Fang2 code and bringing the rest of the code up to
C++23 come later.

Apart from the build and the modules Canine has replaced, the code is still what
was forked: a Windows program that draws through Direct3D 9. It builds and runs as
32-bit and 64-bit. The movies need FFmpeg, which has to be
[installed](docs/BUILD.md#ffmpeg) on the computer.

## What works

Inherited from metal-arms-pc. On retail Xbox data the first two campaign
levels play through and the third loads. See
[`docs/STATUS.md`](docs/STATUS.md) for what was confirmed in game, what is
fixed but untested, and what is known to be broken.

- Custom resolutions, fullscreen or borderless window, Hor+ widescreen
  (plain windowed mode currently opens at the wrong size)
- 2x supersampling (render scale) and MSAA, together or separately
- Anisotropic filtering; shadow maps up to 4096x4096, adjustable shadow
  distance
- Uncapped frame rate over a fixed 60 Hz game tick
- XInput and DirectInput controllers; remappable keyboard and mouse with raw
  mouse input
- OpenAL Soft sound output (stereo, 5.1, 7.1, HRTF headphones)
- Level fog, which the original PC code had switched off
- Many fixes for places where the retail data had moved on from this source
  (see [`docs/retail-data-audit.md`](docs/retail-data-audit.md))

## Building

You need **your own copy of the Xbox game's files**: the master file
`mettlearms_xb.mst` and the files beside it. No game data is included here.

The build needs Windows 10/11, Visual Studio 2026 with MFC, CMake 4.2 or newer
and a Direct3D 9 capable GPU. From the repository root:

```powershell
cmake --preset win32
cmake --build --preset release
```

The output goes to a `build` folder beside the repository, not inside it.
[`docs/BUILD.md`](docs/BUILD.md) has the prerequisites, folder layout, logs
and shader validator.

## Repository layout

- `App/`, `Lib/` - the original game and Fang2 engine source, with the port's
  changes (marked `PC port:` in comments)
- `Lib/Canine/` - our own engine, next to `Lib/Fang2/`. It has the maths so
  far; see [`FIRST.md`](Lib/Canine/FIRST.md) for small modules to do next
- `port/` - the port's own code and tools: the DirectX 8-on-9 layer, a
  shader assembler and validator, test scenes and a tool that
  [compares pictures](docs/BUILD.md#comparing-pictures), crash logging,
  OpenAL Soft, and the retail-data tools
- `docs/` - the plan, status, build notes and retail data audit
- `CMakeLists.txt`, `CMakePresets.json` - the build. Each library has its own
  `CMakeLists.txt` listing what is compiled

## Legal

*Metal Arms: Glitch in the System* was developed by Swingin' Ape Studios and
published by Vivendi Universal Games. This is a fan project and is not
affiliated with or endorsed by any of the rights holders. The original source
code in this repository is as released on the Internet Archive and remains
the property of its owners, as do the third-party libraries that came with it
(Bink, the Intel JPEG Library, NVIDIA's texture tools and others). OpenAL Soft
is used under the LGPL - see [`port/openal/COPYING`](port/openal/COPYING).
stb_image_write is used under the MIT licence - see [`port/stb/LICENSE`](port/stb/LICENSE).
The one piece of game art in the repository, the menu's "Quit Game" word, is
assembled from the game's own lettering by
[`port/menuart/quitword.py`](port/menuart/quitword.py).
