# w_laser.csv — retail layout vs this source

Recovered vocab: `src/port/xbevocab/vocab_LaserL1.inl` (73 fields).
Retail values below come from the in-game fgamedata dump of table `laserl1`.
Source field names come from `CWeaponLaser::m_aUserPropVocab` (25 entries).

## Anchors that are certain

Flag values group fields by *kind*, and identical flags mean the same kind of
field. That plus the self-identifying string values pins these:

| retail | flags | value in data | meaning |
|---|---|---|---|
| [0] | 0x400 | `GWDMwpnP101` | weapon mesh (source [0] apszMeshName) |
| [1] | 0x400 | `Primary_Fire` | fire-point bone |
| [2] | 0x400 | `TF_1shot_01` | muzzle flash name |
| [8] | 0x0d01, **size=8** | 8.5 | a value+derived pair — the `fRoundsPerSec`/`fOORoundsPerSec` shape |
| [47]-[52] | 0x5000 | `None`,`None`,`Laser05b`,`None`,`LsrSmoke5`,`LsrSmoke5` | texture names (source had 2: pszL12_TexName, pszMuzzleTex) |
| [59] | 0x101000 | `LaserL1` | damage profile |
| [60]-[62] | 0x101000 | `None` | three more damage-profile slots (retail addition) |
| [63]-[64] | 0x41000 | `None` | distinct kind, 2 slots |
| [65]-[70] | 0x81000 | `LaserFire`, `LaserCharge`, `LaserBurst1`, `LaserBurst2`, `LaserRic`, `LaserBrstBeep` | **six sound groups** (0x81000 = STRING_TO_SOUND_GROUP; source had one fsndfx handle, hFiringSound) |
| [71]-[72] | 0x800000 | `LaserL1`, `None` | decal defs (source had one: FGAMEDATA_VOCAB_DECAL_DEF) |

## Shape comparison

    source : S×3  F×15  S×2  F×2  S×3          = 25
    retail : S×3  F×44  S×6  F×6  S×14         = 73

Every group grew. The extra sounds (`LaserCharge`, `LaserBurst1/2`,
`LaserBrstBeep`) show retail's laser gained charge and burst firing modes this
build predates — so a chunk of the 44 floats are timings/rates for those modes,
with no counterpart in this source at all.

## Recommended approach

Do **not** try to name all 44 floats. Instead:

1. Paste the recovered vocab verbatim (it is already generated).
2. Give `_UserProps_t` 73 members in the recovered order, naming only the ones
   above; call the rest `fRetailFieldNN` / `pszRetailFieldNN`.
3. Point the existing named fields the code uses at their recovered slots.
   `fRoundsPerSec`/`fOORoundsPerSec` map to the size=8 entry at [8].
4. For anything the code needs that retail no longer supplies in the same place
   (`fClipAmmoMax`, `fReserveAmmoMax`, `fRechargeRate`, cull distances,
   tracer/muzzle dims, target-assist ranges), pick from the float block by
   plausibility and **write down which ones were chosen by inference** — those
   are the values worth checking against gameplay footage later.
5. Guard `fOORechargeRate` again (already done in weapon_laser.cpp) so a wrong
   pick cannot hang the game.

The blaster (45 fields, `vocab_BlasterL1.inl`) is the same exercise and should
be done first — it is smaller, and it is the weapon the player actually starts
level 1 with.
