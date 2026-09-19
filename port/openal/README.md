# OpenAL Soft

Audio output for the PC port: stereo, 5.1/7.1 surround and HRTF for
headphones, with EFX reverb available for later. The DirectSound path stays as
the fallback and as the "classic" option.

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
