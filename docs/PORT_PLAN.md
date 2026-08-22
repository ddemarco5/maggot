# Metal Arms: Glitch in the System — PC Port Plan
**Working folder:** `L:\Metal Arms Glitch in the System PC`
**Source:** archive.org MA-SOURCE release (`ma.zip`, Swingin' Ape internal tree)
**Last updated:** 2026-08-17

---

## 1. Project goals

Port Metal Arms to modern PC using the leaked source, targeting:

- **Renderer:** Direct3D 9 (latest DX9 SDK feature set, SM3.0), evolved from the existing DX8 path
- **Lighting:** extended forward rendering; nearly every level light becomes a dynamic shadow-casting light (exceptions: muzzle flashes and similar transients)
- **Shadows:** keep the existing shadow-map system for the first build; raise resolution (target 4096×4096 for near/hero lights, tiered below that)
- **Materials:** tangent-space normal mapping + parallax occlusion mapping (POM) as a per-material option
- **Post/AA:** SMAA and other modern AA options; general graphics settings menu
- **Audio:** replace DirectSound8 with OpenAL Soft
- **Input:** real keyboard/mouse control scheme (not the dev-only input emulation dialog)
- **QoL:** arbitrary resolutions, windowed/borderless, proper settings persistence

---

## 2. Source audit summary (what we verified in the code)

### Tree layout
- `Lib/Fang2/` — the Fang2 engine. Platform-agnostic core + three backends:
  - `Lib/Fang2/dx/` — shared DirectX 8 renderer/audio used by **both** Xbox and Windows builds (`fdx8*.cpp`)
  - `Lib/Fang2/dx/win/`, `dx/xb/` — thin platform splits
  - `Lib/Fang2/gc/` — GameCube (GX) backend — **ignore entirely for this port**
- `App/ma/` — game code (AI, weapons, bots, missions). Mostly platform-agnostic C++.
  - `App/ma/win/` — **a Windows build already exists**: MFC-hosted Win32 app (`ma_win.cpp`, `.dsp`/`.vcproj`), Swingin' Ape's internal dev build
- Tools: 3ds Max exporter (`Plug/max/ape_export`), asset compilers
- ~1,629 C/C++/header files total

### Key findings (file-level, verified)
| Finding | Where | Impact |
|---|---|---|
| Stock Win32 DX8 device creation (`Direct3DCreate8`, `CreateDevice`, HAL/SW/REF enum) — no Xbox contamination in the Windows path | `fdx8vid.cpp` | DX8→DX9 port is mechanical, not architectural |
| Xbox-specific code cleanly fenced with `FANG_PLATFORM_XB` (5–22 uses per file) | all `fdx8*.cpp` | Easy to strip/ignore |
| Renderer is fixed-function DX8 (texture stage states, FVF) + a few hand-written ps.1.x shaders | `fdx8draw.cpp` (2,165 ln), `fdx8sh.cpp` (6,994 ln) | DX9 keeps fixed-function alive → port first, modernize incrementally |
| Material system already supports multi-pass (`fsh_GetNumDiffusePasses`, `fsh_SetPassIdx`) | `fdx8sh.cpp` | Multi-pass additive lighting infrastructure exists |
| **Shadows are shadow maps, not stencil volumes** — per-light render-to-texture with dedicated shaders | `fdx8shadow.cpp` | Extend, don't replace |
| Shadow buffer pool: 11 buffers (enum: 1×"512" + 2×256 + 8×128; creation code actually makes 256/256/128), format C16_D16 | `fdx8shadow.cpp` lines ~88–93, ~450–492 | Resolution is set in ONE creation function — trivial to raise |
| Shadow buffers assigned by priority/distance with distance fade (`_aShadowSubmit`, `FShadow_ShadowDist_MP`, fade constants) | `fdx8shadow.cpp` ~763, ~1278 | Pool competition system exists; enlarge pool + add static-light caching |
| Fixed-function light cap: `FDX8_MAX_LIGHTS = 8`, clamped by `Caps.MaxActiveLights` | `fdx8.h` line 46, `fdx8.cpp` ~352 | The 8-light limit is per draw call, fixed-function pipeline inherent |
| Per-pixel light path already exists: up to 8 per-pixel spots w/ projection textures + attenuation maps | `fsh_Light_Add`, `fdx8sh.cpp` ~2136–2200 | Foundation for shader-based multi-light forward |
| **Tangent + binormal already in some vertex declarations** (regs 4/5 and 5/6) | `fdx8shaders.h` ~707, ~830 | Tangent-space basis exists for normal mapping/POM; verify exporter emits it for all meshes |
| Existing bump mapping is DX8 EnvMap/EMBM style (`fsh_SetBumpMapTileFactor`, 2D displacement map generation) | `fdx8sh.cpp` ~1972, `fdx8tex.cpp` ~2558 | Reference only; replace with tangent-space normal mapping |
| Audio is DirectSound8 with `IDirectSound3DBuffer` positional sources | `fdx8audio.cpp` (3,977 ln) | Maps cleanly to OpenAL source/listener model |
| Windows "input emulation" is a dev dialog mapping KB → virtual gamepad | `App/ma/win/InputEmulation.cpp` | Design real KB/M scheme fresh |
| Middleware: Bink (RAD, proprietary .libs), NvTriStrip, nv_norm_lib, Mgc (Magic Software geometry) | `Lib/Bink`, `Lib/Mgc`, etc. | Licensing/replacement work — see §7 |

---
## 3. Shadow plan (answers the every-light-shadows / 4096 question)

- **Raising resolution is easy.** All 11 buffers are created in one function (`fdx8shadow.cpp` ~450–492) with hardcoded sizes. Make sizes settings-driven. VRAM at 16-bit C16_D16: a 4096² buffer ≈ 32 MB color + shared depth. A tiered pool (e.g. 2×4096, 4×2048, 8×1024) lands in the few-hundred-MB range — trivial for modern GPUs, but keep it configurable.
- **Better formats on DX9:** move to R32F color targets or DX9 depth-texture tricks (NVIDIA hardware PCF via D24X8 sampling, or INTZ) for quality + free bilinear PCF on NV hardware. Do this *after* the straight port works.
- **"Every light casts shadows":** the existing system already has lights competing for the buffer pool by priority/distance with distance fade. Extension path:
  1. Make the pool size dynamic (config-driven count instead of `NUM_SHADOW_BUFFERS = 11`).
  2. **Static-light caching** — the key trick. Most level lights don't move; render their shadow map once, reuse every frame, invalidate only when geometry moves within the light's volume. Per-frame cost then scales with *dynamic* casters only.
  3. Keep the distance/priority system as the budget enforcer; expose "max shadow casters" and "shadow update budget" as graphics settings.
  4. Flag exceptions (muzzle flashes, explosions) as non-casting via the existing light-flag system (`FLIGHT_FLAG_*` in `flight.h`).

## 5. Materials: normal mapping + POM

- Tangent/binormal registers already exist in vertex declarations — audit the Max exporter + mesh compiler to guarantee tangent basis on **all** meshes, not just the shader paths that had it.
- Replace EMBM bump path with tangent-space normal mapping (ps_2_0 baseline).
- Layer POM (ps_3_0, ray-marched heightmap) as a per-material opt-in for surfaces wanting depth (rock, brick, grates). Needs a height channel in the material/texture pipeline — likely pack height into normal map alpha.
- Both fit cleanly in the forward multi-pass design.

## 6. Phased roadmap

**Phase 0 — Workspace & archaeology**
- [x] Audit source archive
- [x] Set up folder structure in `L:\Metal Arms Glitch in the System PC` (see §8)
- [ ] Get game assets from a retail copy (source zip has code + tools only, no game assets)
- [x] Init git repo; commit pristine source as first commit *(src\, commit c68c8d1)*

**Phase 1 — Make it build (modern toolchain) — IN PROGRESS 2026-08-17**
- [x] Port `ma_win` project files to VS 2022 *(generated vcxproj/sln in `src\msvc\`; generator + source lists in `src\port\projgen\`)*
- [x] Resolve 2003-era MSVC-isms *(anonymous-union deleted operators, default-int, wchar_t via `/Zc:wchar_t-`, missing `sas_user.h` reconstructed)*
- [x] **Went straight to DX9 during first compile** (decided: modern SDK has no DX8 headers; zero downloads needed) — `src\port\dx9shim\` maps the DX8 API surface onto d3d9 + hand-written minimal D3DX + `XGUnswizzleRect` reimplementation
- [x] Shader pipeline: wrote `src\port\shasm\` (ps.1.1/vs.1.1 assembler replacing NVIDIA nvasm) — regenerates all 123 `CompiledPShader/VShader` headers + `fdxsh_psprite.cvs` from in-tree `.nvp/.nvv/.vsh` sources via `src\port\gen_shaders.ps1`; auto-inserts DX9-required `dcl` instructions
- [x] **fang2win: all 130 non-MFC engine files compile** (incl. full renderer)
- [x] **ma_win: all game code compiles** (~250 files)
- [x] MFC component installed; full solution builds (`_AFXDLL`, in-tree `ijl15l.lib`)
- [x] Link pass: **`ma_win.exe` links** (deps: fang2win, smallamx, d3d9, dinput8, dsound, winmm, msacm32, ws2_32, binkw32; runtime `binkw32.dll` copied from `App\pasm2\`)
- [x] **Smoke test: "Mettle Arms Windows Shell" boots and runs on Windows 11** (2026-08-17)
- [x] Assets extracted from Xbox ISO to `assets\` (extract-xiso in `tools\`); retail data is a few compiler revs newer than the leak — master-file version gate relaxed, per-format drift adapted case-by-case (flamer CSV layout, phrases count)
- [x] **2026-08-17: FIRST RENDER — boot menu draws with retail assets** (fonts, strings, UI from mettlearms_xb.mst through the DX9 renderer). Boot flow: dev shell → autorun → in-engine "Choose Bootup Mode" menu
- [x] **2026-08-17: FIRST MILESTONE COMPLETE — a level loads and renders in-game** (WEDMmines01 opening cutscene: geometry, textures, lighting, characters). Controller support added for XInput-class pads; `ma_win.exe autorun` boots straight to Development Mode
- [x] **Collectables fixed** — vocabulary recovered from the retail XBE by shape scan; all tables parse (the floating door-chip should be pickable)
- [ ] **Next: `w_laser.csv` (73 fields) and `w_blaster.csv` (45)** — the only two systems still failing to initialise. Vocabularies already recovered into `srcport�vocabvocab_*.inl`; follow the collectable recipe (paste verbatim, rebuild _UserProps_t to match field-for-field, default anything retail no longer carries)
- [ ] **Timer audit** — the perf overlay reports ~14fps against a visibly much higher rate. Engine detects "4491MHz PentiumIII"; suspect RDTSC calibration. Matters because the same clock likely feeds `FLoop_fPreviousLoopSecs`, so the game may be running at the wrong speed. Compare against QueryPerformanceCounter
- [ ] Redo the flamer from `vocab_FlamerL1.inl` (31 fields) — the earlier hand-realignment predates the recovery tools and is probably wrong
- [ ] Then: sound banks, DSR/>1080p viewport bug, keyboard+mouse, settings menu, Bink playback

**Phase 2 — DX9 port** *(largely folded into Phase 1 via dx9shim)*
- [x] `Direct3DCreate8`→`9`, interface swap, D3DX8 replaced by minimal in-repo shim
- [x] ps.1.x/vs.1.x shaders kept as SM1 bytecode (DX9 accepts it; dcl auto-inserted) — HLSL SM2/3 rewrite deferred to Phase 4
- [ ] Windowed/borderless, arbitrary resolutions, proper alt-tab/device-reset handling
- [ ] Milestone: **feature parity with original on DX9**

**Phase 3 — Audio & input**
- [ ] OpenAL Soft backend replacing `fdx8audio.cpp` (map DS3D buffers → AL sources, listener, doppler/attenuation)
- [ ] Audio codec check: DS path uses ACM (`msacm.h`) — likely ADPCM decode to replace
- [ ] Real KB/M scheme: raw input mouse look, rebindable keys; keep XInput gamepad support
- [ ] Milestone: **fully playable modern build, no legacy APIs**

**Phase 4 — Graphics enhancements**
- [ ] Shadow system: settings-driven resolutions (4096 tier), dynamic pool, static-light caching, all-lights-cast with flag exceptions
- [ ] Lighting: multi-pass additive → SM3.0 multi-light
- [ ] Normal mapping + POM material path; exporter/pipeline tangent audit
- [ ] SMAA post pass + AA options (MSAA where compatible, SMAA default)
- [ ] Graphics options menu + settings persistence

**Phase 5 — Polish / stretch**
- [ ] Bink replacement or licensing decision (FFmpeg-based cutscene playback?)
- [ ] Higher-res texture pipeline via the existing tools
- [ ] Ultrawide/FOV, high-refresh timing audit (check frame-time assumptions in `floop.cpp`)

## 7. Risks & open questions

- **Legal:** this is leaked proprietary source (Metal Arms IP now sits with Activision/Microsoft). No license accompanies the archive. Fine as a private research/hobby project; distribution of a compiled port is a takedown risk. Common community mitigation: distribute patches/build scripts requiring retail assets, or pursue full decompile-style clean separation. Decide before any public release.
- **Middleware:** Bink `.lib`s can't ship; NvTriStrip/nv_norm/Mgc need license review (most Magic Software code was liberally licensed — verify version).
- **Assets:** ✅ done — extracted from the user's Xbox ISO into `assets\` (`mettlearms_xb.mst`, `Movies\`, streaming `.wvs`) with extract-xiso in `tools\`. Textures are pre-swizzled Xbox format, handled by the port's `XGUnswizzleRect` reimplementation.
- **⚠ The leaked source predates the retail disc — data formats have drifted.** Every compiled type on the disc is 1–2 compiler revisions newer than this code expects (GT +2; APE, CSV, MTX, SMA, WVB, FPR, FNT, CAM +1; TGA matches). Consequences seen so far:
  - **Weapon CSVs gained columns.** The flamer was realigned by hand (7 inserted fx strings, a 7th sound, `fSoundRadius` dropped). The **laser is a different weapon in retail** — 73 fields against the source vocab's 25, carrying charge/burst modes with their own sounds that this code has no fields for. The blaster also drifted.
  - **The `.gt` AI graph no longer matches `CAIGraph`.** A `.gt` *is* the object: it's cast onto the struct and pointerized with compiled-in `sizeof()`, so a layout change hands out pointers into unallocated memory. Guarded — levels load without pathfinding.
  - The leak ships **no data files**, so rebuilding data from source is not an option.
  - **Direction to decide:** (a) reverse-engineer the retail formats system by system — faithful to the shipped game, real RE work; (b) obtain a prototype/beta dump whose data matches this build, making everything line up at the cost of retail content; (c) hybrid — keep booting past drifted systems (current state) and fix them in priority order.
  - Tooling that makes (a)/(c) tractable: `fgamedata` prints an expected-type-vs-actual-value dump on mismatch, so realigning a vocabulary is mechanical once the values are visible.
- **The "512" mystery:** shadow enum says 512 but creates 256 — confirm intended sizes when we first run it.
- **MFC dependency** in the win shell — decide keep (fastest) vs replace with plain Win32/SDL2 shell (cleaner long-term).

## 8. Proposed folder structure

```
L:\Metal Arms Glitch in the System PC\
├── archive\              # pristine ma.zip + extracted original (never modified)
├── src\                  # working source tree (git repo root)
│   ├── App\
│   ├── Lib\
│   └── ...
├── assets\               # retail game assets (gitignored)
├── docs\                 # this plan, findings notes, format docs
├── tools\                # modern build scripts, asset repack tools
└── build\                # build output (gitignored)
```

## 9. Immediate next steps

1. Create the folder structure above; drop this file in `docs\`.
2. Extract `ma.zip` → `archive\` (pristine) and copy → `src\`; `git init` in `src\`, commit.
3. Install Visual Studio 2022 (Community is fine) + Windows SDK; grab the legacy DirectX SDK (June 2010) for D3DX9.
4. First code task: get `App/ma/win/ma_win` + `Lib/Fang2` compiling — expect a long tail of small fixes.
5. In parallel: dump retail Xbox assets and map them against the loaders in `Lib/Fang2/ffile.cpp` / `fresload.cpp`.
