# Retail data vs this source

The leaked source predates the retail disc. Game data files are cast or parsed
straight into structs, so any drift between the retail data and the source's
layouts misreads fields silently. This is the record of what was checked, how,
and what changed.

**64-bit:** every layout and size here was checked for a 32-bit build. The files
also store pointers as 4 bytes, so a 64-bit build cannot cast most of them onto
the same structs. Canine, our own engine, describes these layouts, and the loaders
build separate in-memory structs from them, so what is recorded here stays the
reference for the disc side. See [`STATUS.md`](STATUS.md#step-2b-1).

## Tools (`port/xbevocab/`, `port/audio/`)

| tool | what it does |
|---|---|
| `vocabcmp.pl <xbe> <src-root> --unmapped` | Same comparison for vocab tables no map references, located by searching the XBE for their leading flag/size bytes. |
| `vocabcmp.pl <xbe> <src-root> --all` (or table names) | Expands the real vocab macros and enums from the headers and compares every `FGameDataMap_t` table entry by entry (flags, size, min/max) against the retail XBE. `STRUCT` = the loader writes something else; `range` = clamp index differs. **Use this, not hand counts.** |
| `xbevocab.pl <xbe> <Table> [--cpp]` | Dumps one retail vocab table (optionally as C++). |
| `xbescan.pl <xbe> <SIG>` | Finds vocab tables by type signature (`S`/`F`), for tables not reached through a named map (collectables, debris groups). |
| `csvdump.pl <mst> <file.csv> [table]` | Dumps a compiled game-data CSV from the master file - the actual retail values. |
| `wrapcheck.pl <mst> [wrappers$\|igwrappers$] [table...]` | Replays the wrapper front end's per-screen text/mesh/button table checks (with the csv's `include` files merged) and prints any named tables. |
| `scriptnatives.pl <mst> <src-root> [-v \| --calls <native>]` | Decodes retail's compiled scripts and lists natives nothing registers (once a hard crash; now the call is logged and returns 0) and calls whose argument count differs from `SCRIPT_CHECK_NUM_PARAMS` (which only prints; the native runs anyway). `-v` lists every native with the argument counts used; `--calls` prints each call of one native with its arguments - how a native missing from the source gets its real signature. |
| `entityprops.pl <mst> <src-root> [-v]` | Lists the entity properties ("Max User Properties") retail's levels set that nothing in the source interprets - each one is a line of the level's data the game drops, with "Unknown command" in the log. Prefix-matched families (`goodie1`) and `include` show up as unhandled; they aren't. |
| `xbadpcm2wav.pl stream <wvs> <wav>` / `bank <mst> <wvb> <dir>` | Retail Xbox ADPCM to .wav, same layout as the engine. |
| `texdump.py <mst> <name>... [-o dir]` / `--list [substring]` | Retail textures to PNG - the FTexInfo_t header (ftex.h) and the DX8 texel formats, DXT1/3/5 included. Names match with or without the localised `$` and the `.tga`. |
| `mapsweep.py <mst> <src-root>` | Every `fgamedata_ReadFileUsingMap` in App/ma: the tables its map asks for that retail's CSV does not have. The loader skips a missing table silently and leaves the destination as it was (usually zeroes). `vocabcmp.pl` checks fields, not whether a table exists at all. |

## Current state

`vocabcmp.pl --all`: **164 map tables structurally identical to retail, no
range differences.** Not located in the XBE (likely cut or renamed in retail):
`Electronics` (a footstep-sound table in bot.cpp), `StaffL1`, `ImpactL1`.

`vocabcmp.pl --unmapped`: the **23 vocab tables not reached through a map**
(read with `fgamedata_GetTableData*`: debris, decals, explosions, damage and
armor profiles, bot parts, collectables, materials, difficulty, fog, message
boxes, sound groups...) all match retail. These were invisible to the map
audit and hid two bugs: debris groups (all failed to load) and difficulty
(retail has 5 fields per level; the file was rejected, so all difficulties
played the same). Materials' `bLooseDust` clamp is 0..4 in retail (a dust kind).

## What was wrong, by kind

**Mid-table insertions** (fields read from the wrong column):
- blaster (2 floats after damage), laser (73-field rework, slot parse), flamer
  (particles, damage profiles), collectables
- Scout (siren sound group before the det damage profile), Corrosive
  (chest-beat sound group), wall/floor sentry + pillbox + rat gun (the Spew
  gun's heat/smoke block before the damage profile name), AA gun mortar
  (second rate pair), weapon `Gen` (clip-eject debris group stored as a name)

**Kind changes** (same slot, different resolver):
- Snarq gun damage profile declared with the ARMOR vocab (source bug)
- laser and flamer sounds are sound *groups*, not fsndfx handles

**Clamp ranges that changed values:**
- `F32_DATATABLE`: retail has 4.0 at index 12. Every recovered range index
  above 12 was one value high until `F32_DATATABLE_4` was added.
- Predator quad laser `fMaxShotSpread` 0..1 (source 1..100000 forced 1)
- AA gun mortar fire rate min 0.001 (source min 1 raised 0.67/s to 1/s)
- debris priority 0..4, debris mesh `m_bFlatObject` 0..2

**Retail data quirks (not port bugs):** `decals.csv` defines `laserl3` twice;
an explosion definition references damage profile `SentinelCannon` and the
executable asks for `Debris`, neither of which is in retail `damage.csv`.

**Removed in retail:** debris group `bRandomOrientation` (deb_group.csv has 24
fields; all 104 groups failed to load, so no debris spawned).

**Trailing additions** (parsed, not yet used): bot `Gen` death sound group,
Grunt shield armor + two floats, AA gun particles + gunner armor, Elite Guard
staff beam-impact sound, Rat armor profiles.

**Semantic split:** vehicle weapons have player and NPC damage profiles in retail
(`[22]` primary PC, `[23]` primary NPC, `[24]` secondary PC, `[25]` secondary NPC).
The source read `[23]` as the secondary weapon, so the Sentinel machine gun used
the NPC cannon profile. Now selected by the damager's player index.

**Tables retail cut** (`mapsweep.py`, 2026-09-20):
- `w_blaster.csv` has only BlasterL1-L3; BlasterMil and BlasterMil_Possessed
  are gone (the Rivet Gun, Flamer and Spew kept their Mil tables). Zeroed
  props made every blaster unbuildable and failed level 3's load. Fixed:
  variants without a table take BlasterL1's properties.
- `w_staff.csv` does not exist in retail, and the XBE has no StaffL1/ImpactL1
  vocab. `CWeaponStaff::ClassHierarchyLoadSharedResources` fails without it,
  so the first level with an Elite Guard is at risk. Retail must read the
  staff's data from somewhere else (the Elite Guard's bot table gained a
  staff beam-impact sound) - **not yet fixed**.
- `snd_light.csv` does not exist (retail has snd_bot/snd_lev/snd_veh
  instead); light bots log "Could not load 'snd_light.csv'" and have no
  footsteps. Non-fatal, not yet fixed.
- `w_emp.csv` GrenMil_Possessed is a hit inside a comment - not real.

**Collectable types:** retail's enum differs - see STATUS ("Mines 3 direct
load") for the 72-row table decoded from the XBE.

## Binary formats

- **Particles (.fpr):** retail is version 8, 1164 bytes. The only change from
  v7 is two floats after `fSndPitchMultiplier` in each keyframe:
  `fSndPitchMultiplierMax` and `fSndRadius` (data 1.1/35 on laser04, 1/100
  elsewhere; v7 hard-coded radius 100).
- **Wave banks / streams (Xbox ADPCM, tag 0x69):** 36 bytes per channel per
  block; per-channel header {s16 sample, u8 step index, u8 0}; codes low
  nibble first, grouped **4 bytes per channel** (L L L L R R R R ...); output
  is the header sample + 63 codes (the last code is padding). Verified by
  step-index continuity: decoding a block lands exactly on the next header's
  index in 100% of blocks for mono banks, mono speech and stereo music; every
  other layout scores ~4%.
- `.wvs` = `FDX8Data_WvsFile_Header_t` (32 bytes: nNumBytes, fSecs, fFreqHz,
  XBOXADPCMWAVEFORMAT) + ADPCM data. 166 files: mono 11/22 kHz speech,
  stereo 22/44.1 kHz music and ambience.

## Vocab flag groups (low byte = type: 0 string, 1 float, 2 wstring, 3 end)

| flags | meaning | resolved type |
|---|---|---|
| `0x0100` | string pointer only | `cchar *` (points into the CSV) |
| `0x0400` / `0x1400` | copy into main string table | `cchar *` |
| `0x1800` | fsndfx handle | `FSndFx_FxHandle_t` |
| `0x3000` | texture | `FTexDef_t *` |
| `0x5000` | particle | `FParticle_DefHandle_t` |
| `0x9000` | mesh | `FMesh_t *` |
| `0x11000` | debris group | `CFDebrisGroup *` |
| `0x41000` | explosion group | `FExplosion_GroupHandle_t` |
| `0x81000` | **sound group** | `CFSoundGroup *` |
| `0x101000` | damage profile | `CDamageProfile *` |
| `0x201000` | armor profile | `CArmorProfile *` |
| `0x400000` | motif base index | `u32` |
| `0x800000` | decal def | `FDecalDefHandle_t` |
| float `0x0100` / `0x0400` / `0x0800` | clamp / x / 1/x | |
| float `0x4000` | percent to unit | |
| float `0x02000000` / `0x04000000` | to u32 / s32 | |
| `size=8` | x and 1/x pair | two `f32` |

`0x1000` alone is STRING_NONE_TO_NULL ("none" stores NULL). Earlier notes that
called `0x81000` an fsndfx handle were wrong.

## Caveat that still applies

A structural match means the *layout* matches retail. It does not mean the
source's code uses every retail field - several retail additions are parsed but
unused, and the laser's retail rework (charge/burst modes) is only partially
represented. Behaviour differences from those need footage, not tables.
