# Metal Arms: Glitch in the System — PC port

An unofficial PC port of *Metal Arms: Glitch in the System* (Swingin' Ape
Studios, 2003), built from the game's original source code as released on the
Internet Archive.

The goal is a faithful **"hypothetical 2003 PC port"**: the game should look
and play like the Xbox version, with the options a good PC release of the time
would have had — resolutions, antialiasing, higher-resolution shadows, PC
controls and settings. A remaster (modern renderer, new lighting) is a
separate, later project and is deliberately kept out of this one.

## Status

Work in progress. On retail Xbox data the first two campaign levels play
through and the third loads, from a save or straight in. Crashes and missing effects are
still being found and fixed level by level — see
[`docs/STATUS.md`](docs/STATUS.md) for what has been confirmed in game, what
is fixed but untested, and what is known to be broken.

What the port adds or restores so far:

- Custom resolutions, fullscreen or borderless window, Hor+ widescreen
  (plain windowed mode currently opens at the wrong size)
- 2× supersampling (render scale) and MSAA, together or separately
- Anisotropic filtering; shadow maps up to 4096², adjustable shadow distance
- Uncapped frame rate over a fixed 60 Hz game tick
- XInput and DirectInput controllers; remappable keyboard and mouse with raw
  mouse input
- OpenAL Soft sound output (stereo, 5.1, 7.1, HRTF headphones), with the
  original DirectSound path as a fallback
- Level fog, which the original PC code had switched off
- Many fixes for places where the retail data had moved on from this source
  (see [`docs/retail-data-audit.md`](docs/retail-data-audit.md))

## What you need

- **Your own copy of the Xbox game's files** — the master file
  `mettlearms_xb.mst` and the files beside it. No game data is included here.
- Windows 10/11 and a Direct3D 9 capable GPU.
- To build: Visual Studio 2022 (C++ desktop workload + MFC for v143), the
  Windows SDK, and Perl (Git for Windows' copy is enough).

## Building

The build expects this repository to be checked out as a folder named `src`,
with the game files in a sibling `assets` folder; output goes to a sibling
`build` folder:

```
Metal Arms PC\
  src\       <- this repository
  assets\    <- mettlearms_xb.mst and the rest of the Xbox files
  build\     <- created by the build
```

```powershell
git clone <repository url> "Metal Arms PC\src"
cd "Metal Arms PC"
powershell -ExecutionPolicy Bypass -File src\port\gen_shaders.ps1
msbuild src\msvc\ma.sln /p:Configuration=Release /p:Platform=Win32 /m
```

Then run `build\Release\ma_win.exe` and point it at
`assets\mettlearms_xb.mst`. Full details, including logs, crash reports and
the shader validator, are in [`docs/BUILD.md`](docs/BUILD.md).

## Repository layout

- `App/`, `Lib/` — the original game and Fang2 engine source, with the port's
  changes (marked `// PC port:` in the code)
- `port/` — the port's own code and tools: the DirectX 8-on-9 layer, a
  shader assembler and validator, crash logging, OpenAL Soft, and the
  retail-data tools
- `docs/` — status, build notes, the retail data audit, and the port plan
- `msvc/` — the Visual Studio solution (generated; see `docs/BUILD.md`)

## Legal

*Metal Arms: Glitch in the System* was developed by Swingin' Ape Studios and
published by Vivendi Universal Games. This is a fan project and is not
affiliated with or endorsed by any of the rights holders. The original source
code in this repository is as released on the Internet Archive and remains
the property of its owners, as do the third-party libraries that came with it
(Bink, the Intel JPEG Library, NVIDIA's texture tools and others). OpenAL Soft
is used under the LGPL — see [`port/openal/COPYING`](port/openal/COPYING).
The one piece of game art in the repository, the menu's "Quit Game" word, is
assembled from the game's own lettering by
[`port/menuart/quitword.py`](port/menuart/quitword.py).
