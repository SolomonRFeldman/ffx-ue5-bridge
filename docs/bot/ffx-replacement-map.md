# The ReplacementMap: how FFX assets become UE5 assets

Written 2026-08-19. This is a **decision record** of the architecture settled on
2026-08-18/19, not a measurement report — where a claim is measured or still unverified, it says so
inline. Addresses are VAs as they appear in the symbol tables (Fahrenheit RVAs subtract 0x400000).

## The idea

Today UE5 renders FFX by mirroring its captured draws. The end state is a scene where every FFX
asset has been superseded by an authored UE5 asset. The bridge between those two states is the
**ReplacementMap**: a UE5-owned table that marks individual FFX identities as replaced. A marked
identity stops being captured on the FFX side; what appears in its place is entirely UE5's
business — a placed static mesh, a spawned actor, a weather system, or nothing at all. Assets are
replaced one at a time, room by room, while everything unmarked keeps arriving through capture.
(Same shape as RTX Remix: capture → stable identity → substitute at runtime, with the original game
staying simulation-authoritative.)

## The contract

FFX is replacement-ignorant. The full wire relationship:

| what | direction | when |
|---|---|---|
| suppression set (identities to stop capturing) | UE5 → mod | versioned snapshot, republished on startup and on every edit |
| level name (the scene key) + display name | mod → UE5 | unconditional |
| actor lifecycle + transforms | mod → UE5 | unconditional, from the `Actor` struct |
| captured draws/geometry/materials | mod → UE5 | everything not suppressed |

Two rules make this safe:

- **The ReplacementMap never changes what state FFX emits — only what capture it skips.** UE5 may
  or may not consume the actor stream; FFX neither knows nor cares.
- **Actor state comes from the gameplay root, never derived from draws.** Character transforms live
  in `Actor` (`chr_pos_vec` etc., `Globals.actors`); their draws are anonymous clones
  (`m_objID == 0xCDCDCDCD`). If actor state were inferred from rendering, suppressing a character's
  draws would destroy its position stream. Structurally sourced state cannot be broken by
  suppression.

The actor-identity half of the map (which FFX actor is played by which UE5 actor) never crosses the
wire at all — it is UE5-side bookkeeping.

## The ReplacementMap itself

UE5-owned, persisted in the UE project. Three entry kinds:

| kind | meaning | where the UE5 side lives |
|---|---|---|
| replace-with-placed-art | authored art stands in the room's level; entry contributes suppression + an optional binding (the placed actor carries its FFX key so state can drive it) | placed in the room `.umap` |
| spawn-actor | global: FFX actor identity → UE5 class, spawned on lifecycle, driven by the transform stream | class reference in the map |
| suppress-only | no replacement; the FFX asset is simply deleted | nothing |

The two tiers (per-room vs global) fall out of this as **authored vs spawned**.
Suppress-only earns its place because much of early per-room work is deleting PS2 fakery UE5's
lighting already covers — baked shadow decals, light-shaft cards, the sky dome.

**Keys are authored identity, never runtime ids.** `MeshId` is a session-local counter
(`_nextMeshId++` in `MeshGeometryIdentity`) and must never appear in the map. The stable key is
(cluster path, shape name), already resolved per PMesh into `MeshGeometryIdentity._assetByMesh`
(`fahrenheit/mods/ffx-ue5/src/SceneCapture/StaticMesh/`). Actor key = the character cluster path
(`chr/pc/c001` = Tidus). Caveats before first use: mesh-instance names read back missing their
first character (normalize before matching), and per-room (path, shape) uniqueness should be
confirmed from one session's logs — no hash/GUID layer unless a real collision shows up.

**Transport: one more named MMF section** on the existing `SharedMemoryChannel.cs` ↔
`FFXSharedMemoryChannel.cpp` pattern (both sides create-or-open; the input path already proves the
UE5→mod direction). Snapshot layout: seqlock version counter (odd while writing), entry count, flat
UTF-8 (cluster path, shape name) entries. A flat whole-game set suffices — map cluster paths encode
`<area>/<room>` in themselves, so no per-room push protocol exists. The current accessor API is
scalar-only and needs a byte-span read added. MMF is the wire, not the store.

**The mod evaluates suppression live, never baked at capture.** On a snapshot-version or
scene-generation bump it intersects the entries against `_assetByMesh` into a pointer set; the
per-draw check at the `renderMeshInstance` chokepoint (0x5B9C30) is an O(1) lookup. Consequences:
editor edits apply next frame, and UE5 connecting after FFX already loaded a scene needs no
recapture protocol — already-captured statics just stop being replayed.

## Scene identity

**Measured 2026-08-19 (SceneLoadProbe, FfxUe5.DataSyncModule.log).** The level key is the name FFX
gives the scene it installed, read from the level object at `*(*(u32*)0x8CB9D8 + 0xFAF0) & ~1`
(RVAs; VA = +0x400000):

- Form is `<kind>/<area>/<folder>` - `map/bsil/bsil05`, `btlmap/bsil/bsil05_a` - identical to the
  segment the PS3 cluster paths carry, so it joins directly to capture and to ReplacementMap keys.
- It is written inside `graphicFieldMapLoad` (RVA `0x2403C0`, cdecl, `(char* mapFilePath, int slot)`),
  the one call both the field installer and the async battle loader funnel through. Field and battle
  are one mechanism; the `map/` vs `btlmap/` prefix discriminates them.
- The path it is derived from is a PS2-era virtual path (`host0:/ffx/master/jppc/map/bsil/bsil05/bin/mapout.txa`,
  extension `.txa` or `.vpa` depending on loader). FFX HD keeps the legacy name table and
  macro-substitutes at resolve time - **never key on the file path, only on the extracted name.**
- It persists between installs and is written on the game-loop thread, so a `PostUpdate` poll can
  never observe it half-swapped. No hook is needed to consume it.

The channel carries the level name, the display name and whether a field script holds the player. Other gameplay state was on it
briefly with no consumer and was removed; it is free to lead or lag the key whenever something
needs it, and the values are `SaveData.current_room_id` (u16, +0x0 of save data at `0xD2CA90`),
`current_spawnpoint` (+0xC), and `Btl.battle_state` (+0x10 of `0xD2A8D0`). Battle vs field needs
none of them - the level name's `btlmap/` prefix carries its own kind.

The human-readable name comes from `AtelGetSaveDicName(save_dic_index, 0)` (RVA `0x46C3C0`, cdecl,
returns a game-encoded null-terminated string for `FhEncoding.decode`), indexed by
`SaveData.atel_save_dic_index` (+0xE). It is the script dictionary's save-point location name in the
player's text language, so it is coarser than a room and **not** language-stable - it prefixes level
assets for readability only, while lookup matches the folder suffix.

Superseded by the above, recorded so they are not re-derived:

- `now_eventjump_map_no` (+0x4 of save data) is a clean 1:1 map number - `bsil01=66, bsil02=67,
  bsil05=70, kami00=300, hiku08=388, hiku21=401, titl00=690`, sequential within the folder listing.
  The scene file-table index is exactly `mapNo*2`. Usable as a compact integer key if the string
  ever becomes inconvenient.
- The scene-install record at `0x1534ED4`/`ED8`/`EDC`/`EE0` (archive id + file index; **`0x13` is
  field**, contrary to an earlier reading) is *not* usable as current-scene state: the async loader
  zeroes all four to `-1` on battle entry and never restores them.
- The battle encounter word at `0xD2C254` (`& 0x3ff` arena id, `& 0x400` fight-on-field-map) is read
  live by the battle state machine but goes stale after a battle ends.

## Levels and battle transitions

One **persisted `.umap` per scene key**, created on first visit (or pre-generated from the 299-room
list), streamed additively under a persistent root level that owns the global rig (lighting, water).
Persistence is what gives placed replacement art somewhere durable to live. The 47 rooms that ship
no 3D geometry are the extreme case: whole room authored, everything suppressed.

**Measured (FhClusterMapModule logs, 2026-07-26/27):** FFX fully releases the field map cluster on
battle entry and re-registers it fresh on exit, every battle — `map/klyt/klyt00 →
btlmap/klyt/klyt00_a → map/klyt/klyt00`, same cycle for `bsil05`. Battle transitions are full
scene swaps at the Phyre level; the shatter transition and post-battle fade are load-cover windows.
Capture's generation reset already rides this (battles were captured through it in July 2026).

Therefore the streaming rule is **match the cover window, never block**:

- Entering a room streams its level plus its *possible arena levels* — the small set of
  battlefield ids in that room's encounter table, usually one — loaded but hidden.
- Battle entry and exit are visibility flips. The authored field level stays resident through
  battle (UE5 does not mimic FFX's unload); only the captured mirror layer churns, during FFX's
  own fade, exactly like any room entry.
- Script-forced arenas not in the table async-load inside the transition window — the same window
  FFX uses natively, so UE5 is never slower than the game. Suppression cannot race level loads:
  the set is global and independent of them.

## Authoring: transient level import

Decided 2026-08-19, first slice built the same day. Marking assets replaced happens against a
**transient editor import of the room's source geometry**, not against the live mirror — the mirror
stays uncoupled from dev-time tasks, and capture-sourced snapshots would inherit FFX's culling and
the actor stream. The geometry is read on demand from
the room file the player's own game loads:

- UE5 editor asks for a room over the `FFX_UE5_LevelExtract` MMF; the mod force-loads the map
  cluster via `ClusterManager::loadPCluster` (works from anywhere, title screen included), captures
  vertex/index bytes off `CreateBuffer` during the load, correlates them to PMesh segments by the
  data block's `m_buffers.m_u` out-slot address, and writes a flat `FXLV` payload (positions,
  normals, colours, uvs, indices per segment; objects keyed by instance name). The cluster is
  released afterwards.
- The walk enumerates the cluster's own instances, so actors never appear and culling is
  irrelevant — the room is complete, with authored normals the SO stream cannot carry.
- Everything lives in the mod (`src/LevelExtract/`); always on — idle cost is one MMF poll per
  tick and a disarmed bool check per CreateBuffer. The only fahrenheit-src addition is
  `FhClusterMap.objects_of`, the inverse of `try_get_source`.
- UE5 side: the "FFX Proxies" toolbar button derives the room from the open level's name, requests
  the payload, and spawns transient one-actor-per-PMeshInstance proxies tagged
  (FFXProxy, level name, shape name) — the click surface for authoring ReplacementMap entries.

World VFX (see known holes) never appear in this import; their authoring surface is a live effect
draw list keyed by texture path, not clickable proxies.

## Sequencing

1. **First slice:** level name onto the wire → per-scene level auto-load → one ReplacementMap entry:
   the Besaid skydome (suppress + placed sky/weather actor). Proves every mechanism —
   identity, MMF snapshot, mod-side suppression, level persistence.
   *Partially built 2026-08-19: the `FFX_UE5_Scene` identity channel (level name + display name)
   and `UFFXLevelDirectorSubsystem` (streams `/Game/FFX/Levels/RoomBase` under the room's own
   `<Place>_<folder>` levels, which are made in the editor and never at play time; field kept through battle) exist; the
   ReplacementMap itself and mod-side suppression are still open.*
2. **The actor tier** (built 2026-10-19, once clip playback existed): `ActorReplacements` (model →
   class, or empty to delete), consumed by the actor hub. See "Actor hub" in `ffx-character-animation.md`.
3. Out of scope and unaffected: effects (keyed by magic id, own pipeline), UI mirror, screen
   filters.

## Known holes and pending verifications

- Mod-side matching (`MeshGeometryIdentity.MatchesSuppression`) scans every entry with string
  allocations, per newly identified mesh and per known mesh on each snapshot. Fine at tens of entries;
  at hundreds it would hitch scene loads. The fix is a segment-keyed dictionary built per snapshot.
  Not done until a pack that size exists or a load hitch is measured.
- CPU-written `PDynamicMesh` foliage has no identity (its buffers are never named by any PMesh
  walk) — it cannot be replaced until an identity for it exists.
- Ambient world VFX (measured 2026-08-19: the Besaid waterfall) render through the **effects pass**,
  not as map cluster geometry — draws classify via
  `SceneEffectClassifier`. Mesh-key suppression cannot touch them; they need a
  suppress-effect-by-texture-path entry kind. **Verified live at the falls (`EffectTextureProbe`,
  20260819_205826 log):** the draws bind the room's `fp/tex/d3d11/*` set on t1 with resolvable
  paths — water sheets (14336), foam (14400/14592), 16-frame mist (13888) and rainbow (13824)
  flipbooks — under Premultiplied/StraightAlpha(+CameraFade) variants. Spell textures come from
  other roots (`yonishi_data/.../bat_eff`), so ambient-vs-spell is distinguishable by path alone.
- Verify live, one session each: `battle_state` value meanings; per-room (path, shape name)
  uniqueness; how often `atel_save_dic_index` actually moves (save points only, or per area).
- Whether two rooms ever share one level name, which would make them share a `.umap`.
