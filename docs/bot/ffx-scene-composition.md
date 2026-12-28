# What an FFX scene is made of

Written 2026-08-18 for the question "what would map 1:1 to a UE5 level?". Everything below was
measured from the shipped data, the Phyre symbol table, or capture logs; the method is stated per
section so any claim can be re-checked. Nothing here is inferred from prior bot docs.

## Three things are called "scene", and they nest

| layer | identity | where it lives |
|---|---|---|
| **Room** — game logic | `SaveData.current_room_id` (u16) + `current_spawnpoint` | `fahrenheit-src/src/core/ffx/savedata.cs:199`, live at `Globals.save_data` |
| **World** — Phyre | the set of clusters currently added to `PWorld` | `Phyre::PWorld::addCluster` `0x443320` / `removeCluster` `0x443c40` |
| **Draw stream** | per-frame `renderMeshInstance` calls | `0x5b9c30`, what the mod captures today |

FFX drives the middle layer from its own `PhyreScene` namespace (`functions.common.csv`):
`asyncDoFieldMapLoadTask`, `onFieldMapAssetLoaded`, `registClustersToAddToWorld`,
`asyncDoLoadCharacterTask`, `removeChrFromPipeline`, `loadMapVFXTexture`,
`loadPersistentVFXTexture`, `setMeshInstanceWorldMatrix`, `setMeshVisible`,
`setMaterialVisibilityBySetAlpha`, `setMinimapCameraWorldMatrix`, `setTextureVideoInfo`,
`isDrawingNonUI2DScene`.

The room id is the only stable authored identity — the cluster set changes as characters come and
go, and 260–670 clusters are live per generation in practice (`[scene] generation N` lines in
`FfxUe5.SceneCaptureModule.log`).

## A room's files

Render data, `ffx_data/gamedata/ps3data/map/<area>/<room>/`:

| path | contents |
|---|---|
| `<room>.ahwin32` | generated C++ manifest: full file list plus named indices — `<room>_ColorCorrection` (per-room grading LUT), `vfxtex_start`/`vfxtex_end`, sometimes `textureAnimation` |
| `mdl/d3d11/<room>.dae.phyre` | **one** cluster holding all room geometry |
| `tex/d3d11/*.dds.phyre` | room textures; names are PS2 VRAM address/format/x/y/w/h |
| `fp/tex/d3d11/*` | the room's **VFX texture set** — the `vfxtex_start..vfxtex_end` index range points at exactly these files (verified on bsil02: 1..9 = its 9 fp files; azit00: 0..3 = its 4) |
| `2d/` (optional) | a second cluster: pre-rendered backdrop as screen-space quads in 512x448 PS2 space, plus `textureanimation.ags.phyre` |

Only two master shaders are ever referenced by a map manifest: `PhyreDefaultLitShader` and
`PhyreUVAnimationShader` (plus per-material hash variants).

Room shape across the 299 map folders (43 areas):

| 3D | 2D backdrop | count |
|---|---|---|
| yes | no | 148 |
| yes | yes | 69 |
| **no** | yes | **47** |
| yes | 2d without fp | 15 |
| no | 2d only | 11 |
| yes, no fp | no | 8 |

Field data, in the game's legacy data root:

| path | contents |
|---|---|
| `map/<area>/<room>/bin/mapout.vpa` | magic `MAP1` — the walkmesh (see below). 433 files, one per room including 2D-only ones |
| `event/obj/<xx>/<room><nn>/<room><nn>.ebp` | magic `EV01` — the room's Atel event script, one per room visit variant |
| `event/obj/<xx>/<room><nn>/*.mgrp` | motion group (`ChN_ReadSystemMGRP`, `Ch_DisposeAllMGRP`) |

So the render assets and the gameplay data for one room live in two different data roots with
different naming — that split is the single most surprising thing about FFX's scene layout.

## Inside the map cluster

`PCluster` holds one `PInstanceList` per type. bsil02 has 24 mesh instances (18 static, 6 animated);
each `PMesh` carries 1–17 `PMeshSegment`s (`BXASC054_0Shape` has 17). Measured from
`[mesh-structure]` lines in `fahrenheit/logs/20260817_025318/FfxUe5.SceneCaptureModule.log`.

```
PMeshInstance   m_mesh +0x00  m_localToWorldMatrix +0x04  m_animCt +0x30  m_name +0x2C  m_objID +0x58
  └─ PMesh              m_meshSegments +0x00
       └─ PMeshSegment  vertex data +0x28          <- Phyre's material unit
            └─ PDataBlock  buffers +0x18
                 └─ ID3D11Buffer, one per attribute slot
```

Vertices are not interleaved: slot 0 position (local), slot 1 authored normals, slot 2 `COLOR0`
float4 = baked shading rgb + blend weight in alpha, slot 3 UV. Details in `ffx-source-geometry.md`.

Mesh instance names read back missing their first character (`cene0layer13Shape`), so never match
them against a literal.

## What a scene does *not* contain

- **No lights.** No `PLight` in any of the 62 clusters surveyed (`phyre-clusters.md`). Room lighting
  is baked into vertex colour; characters are lit by `Phyre::CharacterLighting::setShadeColor` /
  `calcShadeCoeffWithConfidence` / `graphicCharacterLightingSetLightDir`, fed per actor from
  `Actor.chr_shade_r/g/b_vec` at `+0x330`. There is nothing importable as a UE5 light in the scene files;
  the room's character lighting is read live instead, from the renderer's rig, the room script's point lights and
  the walkmesh's corner shade (`upper`, below) (mod `src/GameState/Level/`, plugin `FFX Room Lights`).
- **No animation clips** in mesh clusters.
- **No collision or navigation** — that is the VPA, an entirely separate file lineage.
- **No actor placement.** Characters load as their own clusters and draw through per-actor *clones*
  (`m_objID == 0xCDCDCDCD`); their transform comes from FFX's `Actor` struct (pos/rot/scale/shade/
  transparency/neck IK/26 sub-positions), driven by the event script.

## The walkmesh (`mapout.vpa`)

Decoded and validated 2026-08-18 by parsing all 433 files. The runtime form is already mapped in
`fahrenheit-src/src/core/ffx/vpa.cs` and reachable live at `Globals.Map.tris/vertices/navmesh/
tri_count/scale`; what follows is the on-disk layout, which was not previously recorded.

### File layout

```
0x00  "MAP1"
0x08  section offset table, fixed slots (u32 each, 0 = absent)
        slot 4 (file offset 0x18) is the nav section in all 327 files that have one
0x80  first section
```

Nav section:

```
+0x00  header
         +0x0A  u16   vertex_count
         +0x0C  f32   scale
         +0x18  u32   vertices_offset      (always 0x20)
         +0x1C  u32   tri_info_offset
+0x20         vertex_count x VpaVertex (8 bytes: 3 x i16 + 1 unused i16, always 0)
              optional 8-byte "DEWPRISM" tag (present in 154 of 327 files, absent in 173)
              triangle_count x VpaTri (16 bytes: 3 x i16 vertex idx, 3 x i16 neighbour idx, u32 flags)
+tri_info_offset  u32[4] = { 0, 0, triangle_count, triangle_offset }
```

The tri_info record is self-checking: `triangle_offset + 16 * triangle_count == tri_info_offset` in
every file. That identity is how the nav section is located reliably — the `DEWPRISM` tag is
optional padding, not a format marker.

### Survey of all 433 files

- 327 real walkmeshes, 103 empty 64-byte stubs, 3 unresolved (`genk07`, `test11`, `titl01`)
- 179,438 vertices and 289,810 triangles total
- **0** out-of-range vertex references; 230 asymmetric neighbour links out of ~800k (0.03%);
  69,112 border edges (`-1`)
- smallest walkmesh 2 triangles (`genk10`, `ssbt00`), largest 17,665 (`kino01`)
- 127 distinct `scale` values, so scale is per-room and must be read per room

### Triangle flags

`VpaTri.data` bitfield populations over all 289,810 triangles:

| field (as `vpa.cs` splits it) | values seen |
|---|---|
| `collision_group` bits 0–6 | 16 distinct; `0`:264733, `49`:12587, `14`:6087, `48`:3898, `50`:1303, `1`:663 … |
| `battle_zone` bits 7–8 | `0`:277746, `1`:6055, `3`:5625, `2`:384 |
| `unk1` bits 9–10 | `0`:278503, `1`:10310, `2`:981, `3`:16 |
| `location` bits 11–12 | `0`:273192, `1`:12912, `2`:3706 |
| `unk2` bits 13–14 | `0`:289410, `3`:331, `1`:69 |
| `sound_type` bits 15–16 | `0`:273502, `1`:14526, `2`:1347, `3`:435 |
| `upper` bits 17–31 | 4352 distinct, `0x7FFF` on 143,623 (49.6%) and `0` on 25,200 |

`collision_group` is probably narrower than `vpa.cs` states. Split separately, bits 0–3 take values
0–14 (the enum's `Pass`/`BlockAll`/`BlockNPC`/`BlockPlayer` = 0/1/2/14 all fit) while bits 4–6 take
only `{0: 271483, 3: 18327}`. A 4-bit group plus a 3-bit flag explains the data; a 7-bit group makes
`49` and `48` unexplained neighbours of `1` and `0`. Not proven, but the shape is hard to read any
other way.

`upper` is three 5-bit corner brightnesses, one per vertex in order (0 dark, 31 fully lit), so `0x7FFF` is a fully
lit triangle. Each frame an actor that takes walkmesh shade (actor+0x194 & 0x40000) blends its triangle's three
by distance to the corners (`FUN_00834110`) and eases its spot (actor+0x36C) toward that, and FFX scales the
actor's light by 0.15 + 0.85 x spot.

### Coordinate space

Vertices are i16, divided by the section's `scale`. For bsil02 (`scale` = 1487.615):

| | x | y | z |
|---|---|---|---|
| walkmesh / scale | -18.02 … 20.65 | -6.13 … 0.61 | -13.21 … 9.20 |
| render world (86 meshes, skydome excluded) | -20.77 … 26.50 | -1.08 … 16.07 | -13.87 … 11.86 |

X and Z land in the same space directly. Y does not: the walkmesh Y range negated is
`-0.61 … 6.13`, which sits neatly inside the geometry's `-1.08 … 16.07`, whereas unnegated it would
put the walkable floor below the lowest geometry. So `world = (x/scale, -y/scale, z/scale)` is the
reading the data supports. **Confirm before building on it** — see open questions.

The excluded mesh is a ±198.62 skydome, worth remembering when auto-fitting level bounds.

## The event script (`.ebp`)

`EV01`, then a 6-slot chunk offset table at +0x04; the first chunk is `AtelScriptChunk`
(`fahrenheit-src/src/core/atel/script_chunk.cs`). Verified by parsing `bsil0200.ebp`: 28 scripts (27
non-subroutine), main script index 13, name string `bsil0200`, and 3 map
entrances, each a rotation and a position.

`MapEntrance` = the room's spawn points, indexed by `SaveData.current_spawnpoint`. These are the
PlayerStart equivalents, and they are in the script, not in any render asset.

## Mapping to a UE5 level

One level per **room id**, not per cluster. The level owns:

| FFX | UE5 |
|---|---|
| map cluster geometry | per-PMesh `UStaticMesh`, one section per segment — what the static pipeline already builds |
| `<room>_ColorCorrection` LUT | level colour grading |
| `fp/tex` vfxtex set | level VFX texture set |
| `mapout.vpa` triangles | nav mesh + collision (`collision_group`), encounter volumes (`battle_zone`), footstep surface (`sound_type`) |
| `.ebp` map entrances | PlayerStart, one per spawnpoint index |
| character clusters + `Actor` slots | spawned actors, transform driven per frame from `Actor` |
| 2D backdrop cluster | screen-space backdrop pass |

The 47 rooms that ship *no* 3D geometry at all are a real content gap, not a bug to debug later:
there is nothing to capture in them, and a UE5 level for one of those has to be authored.

## Open questions

- The rest of `mapout.vpa`. The large first section (0xEBBE0 in bsil02) and two trailing sections are
  undecoded; one begins `YNDT` / `YNGM`.
- The Y negation above, and the unit of the `.ebp` entrance positions — entrance 0 lies
  outside the walkmesh's x range (render units), so the script uses a different scale.
  Both settle in one live experiment: read `Actor.chr_pos_vec` for the player plus
  `Globals.Map.scale`, and compare against the walkmesh triangle the player is standing on.
- Per-room fog/environment. `Sg_DrawSetEnvironment` is named but unexplored.
- `location`, `unk1`, `unk2` in the triangle flags.
