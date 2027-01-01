# OpenAL Soft

Audio output for the game: stereo, 5.1/7.1 surround and HRTF for headphones,
with EFX reverb available for later. This is the backend maggot keeps. The
DirectSound path is still there as the fallback and the "Classic" option, but
it is part of the legacy backend this fork is moving away from.

**64-bit:** the DLL here is the 32-bit build, which a 64-bit `ma_win.exe` cannot
load. [`docs/PORT_PLAN.md`](../../docs/PORT_PLAN.md#libraries) has the 64-bit
`soft_oal.dll` as still to be added, with its hash in the table below. Until then a 64-bit
build falls back to DirectSound.

1.25.2 was still the latest stable release when last checked, on 2026-12-31.

| | |
|---|---|
| Version | 1.25.2 (2026-05-12) |
| Source | https://github.com/kcat/openal-soft/releases/tag/1.25.2, `openal-soft-1.25.2-bin.zip` |
| Zip SHA-256 | `67a0c4b800bd860c93c04f38caf8cbe4875f9c84700ac430efc451f70e265434` |
| `bin/Win32/soft_oal.dll` SHA-256 | `606cf8b4c22c7ae00813585279ac045115907bc66d1483eb26355907021ea4b0` |
| Licence | LGPL 2 (`COPYING`); pffft (`LICENSE-pffft`) |

Only what the game uses is kept: the public headers (`include/AL`), the 32-bit
DLL, and the licences. The DLL is used unmodified and loaded at run time
(`LoadLibrary("soft_oal.dll")` in `Lib/Fang2/dx/fdx8openal.cpp`), so there is
nothing to link against, a missing DLL falls back to DirectSound instead of
stopping the game, and a player can drop in a newer OpenAL Soft build. The
post-build step copies the DLL beside `ma_win.exe`. HRTF data is built into the
DLL (the default MIT KEMAR set).

Loading `soft_oal.dll` by name rather than `OpenAL32.dll` is deliberate: an
installed OpenAL router (Creative's, for one) could otherwise hand us a driver
without the ALC_SOFT_output_mode / HRTF / direct-channel extensions this port
relies on.
