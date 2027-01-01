# FFmpeg

Decodes the game's movies, which are Bink files. `Lib/Canine/movie` plays them with it.

**The game doesn't come with these DLLs.** It expects FFmpeg to be installed on the player's computer, in a
folder on the `PATH`, and [says so](../../docs/BUILD.md#ffmpeg) if it isn't there. This build is for
compiling the game and for trying it out.

**We build it ourselves,** in 32-bit and 64-bit, from the unmodified source in `dep_src/ffmpeg-9.1`,
beside the repository. Run this once, before configuring the game:

```powershell
cmake -P port/ffmpeg/build.cmake
```

It installs the headers, the `.lib` files and the DLLs in `shared_libs/x86` and `shared_libs/x64`.

| | |
|---|---|
| Version | 9.1 (2026-11-20), the latest stable release on 2026-12-31 |
| Source | https://ffmpeg.org/releases/ |
| Libraries | avcodec, avformat and avutil, about 2 MB together |
| In it | The Bink demuxer, the Bink video decoder, both Bink audio decoders and reading from files. Nothing else |
| Compiler | The same v145 tools as the game |
| Also needed | `sh`, from Git for Windows, and `make` (`choco install make`), because FFmpeg's build is made of shell scripts and makefiles |
| Licence | LGPL 2.1 or later (`COPYING.LGPLv2.1`). Don't add `--enable-gpl` or `--enable-nonfree` |

## How the game's build finds it

`find_package(FFmpeg)` looks in `CMAKE_PREFIX_PATH` first, then in `shared_libs`. FFmpeg makes no
CMake package of its own, so `cmake/FindFFmpeg.cmake` tells CMake how to find it.

FFmpeg can be built without most of its parts, and a Bink decoder that is missing would only show
when a movie is played. So each time the game is configured, CMake compiles and runs `has_bink.c`,
which asks the DLLs for the parts we need. Without them, CMake stops and lists what is missing.

## No assembler code

The DLLs are built without FFmpeg's assembler code, which would need `nasm`. There is none for Bink
video, and a frame takes about half a millisecond to decode.
