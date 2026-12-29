# Effect replacement: design shaping

Written 2026-11-01. Design exploration, not a settled decision record. Every FFX fact below is marked
**measured** (seen live through the PoC probe `EffectOwnershipProbeModule`, retired in favour of the v1
implementation; it is in git history at the commit that attributes resident battle effects),
**decompiled** (read in Ghidra, not yet observed live) or **open**. Addresses are VAs; the mod's
RVAs subtract 0x400000.

## Goal

Let a mod author replace an FFX effect — Lulu's Fire, the Besaid waterfall — with anything UE5 can
render: a Niagara system, a water body, a mesh with a flow material, a light. The replacement chooses
how much of FFX it listens to, from nothing (hand-placed art) to FFX's own per-frame particles.

## What FFX actually has

Effects are not one thing in FFX. There are four owners, and all four (OEF2 inferred) draw through the same Phyre VFX
render objects (`graphicVFXCreate` 0x644DE0 / `graphicVFXUpdate` 0x6458A0, objects are
`VFXDynamicGeometry`, Fahrenheit `vfx.cs`). That shared sink is what lets one capture path serve all
four, and the owner is what a replacement keys on. Field particles and spells are measured end to end;
resident effects are confirmed as VFX objects but not yet attributed to an ET unit live.

### 1. Field particles ("fp"): the waterfall

Authored per room, in the map file (MAP1 container section 10, `FpInit` 0x72A7F0). Battle maps have
their own table (`btlmap/bsil/bsil05_a` has 9 entries, measured 2026-11-09). **Measured** at `map/bsil/bsil05`: 51 entries.

- **Entry** (header at `*0xD2C258`, +4 u16 count, entries at +0x20, 0x50 each): position, euler
  rotation, scale, start delay, particle program index, cull distance, **script ID** (+0x44, 0 = none),
  **group** (+0x46). In bsil05 only entries 48–50 carry IDs; the other 48 are anonymous ambient
  emitters. Programs are shared: 16 entries run program 1, 9 run program 3, 7 run program 6; 16
  programs in all. Waterfall sheets are programs 0/4/7, mist 1/2/6/9, lens flare 11, save sphere
  13–15 (see [Level effects](#level-effects-rules-list-fp-entries-written-per-definition)).
- **Live state** (`FpPart[128]` 0xD2C260, stride 0x80): run state (STOP / countdown / running /
  ending), live position/rotation/scale (+0x40/+0x50/+0x60), colour (+0x70, room tint).
- **Binding** (`FpBind[128]` 0xD30260, stride 0x4C): display-off flag 0x10; bound to a character bone,
  map group or map part, with an offset matrix. **Measured**: bsil05 entry 48 is bound to a character.
- **Lifecycle** (decompiled): room load starts them; event scripts start/stop/show/hide by ID or group,
  bind them to bones, move them, and **wait on their state** (calls 0x8004/0x8005). So FFX must keep
  running a replaced effect — suppression has to be UE5-side (see [Contract](#contract)).
- **Per frame** (decompiled, attribution measured): `pppFpLoop` 0x729AB0 sets `g_fpCurIndex`
  (0xC3A504) for each entry, computes its world matrix into `g_pppWorldMtx` 0x230FFA0, then runs its
  programs, which create/update VFX objects. **Measured**: every VFX object in bsil05 attributes to an
  entry this way — nothing unowned on the field.

Stable identity: **(level name, entry index)**, with (level, ID) as an alias where ID ≠ 0. The level
name is the same scene key the ReplacementMap already uses.

### 2. Spells: magic DLLs

One `magic_XXXX.dll` per spell (581), one loaded at a time; a battle command picks one of two ids
(`Command.anim_1/anim_2`, +0x10/+0x12). A single DLL does cast, projectile and impact.

Per battle character (`*0x011334D4`, stride 0xF90, ids 0–0x1E; monsters 0x14–0x1B) the effect state
byte at +0xDFB runs a state machine. **Measured**, Yuna casting Fira on the first monster:

```
tick 22629  chr 01  0 -> 16   request          magic=0052
tick 22631  chr 01 16 -> 2    cast motion      targets=[14]
tick 22667  chr 01  2 -> 3    waiting on load
tick 22668  chr 01  3 -> 4    START  (DLL table[0], handle counter 0 -> 1)
tick 22671  chr 01  4 -> 5    HIT    (DLL calls api 0x388; target reactions play)
tick 22747  chr 01  5 -> 6    FINISH (DLL calls api 0x358)
tick 22748  chr 01  6 -> 0    cleanup, DLL unloaded
```

- Caster = the chr slot; targets = the byte list at chr+0xD40 (and mask at +0xDC0); instance
  = (caster, counter at +0xE1C).
- Damage numbers, HP and the next turn are gated on the DLL's own calls (api 0x3BC per hit, 0x358
  finish). **FFX's DLL must keep running; UE5 can only mirror its timeline.**
- `DAT_0113335C` is 1 exactly while the loaded DLL's per-frame calls run (`FUN_00787e00`).
  **Measured**: 118 VFX objects attributed to magic 0052 during the cast.
- There is no per-effect world origin in exe state; the DLL builds matrices from caster/target
  positions (api 0x364 live model position, 0x84C home position) in its own memory.

### 3. Resident battle effects ("other")

The yonishi "ET" engine (decompiled; module table `*0xC48D88`, update `FUN_00800610`, draw
`FUN_00800670`; world 1 is the magic DLLs' world, world 0 the resident one). Identity is
**(source, effNo)**, source being one of three effect files:

- **battle common** (`DAT_0112A95C`, loaded at battle start, effNo 0x02–0x4D used): result effects
  shared by attacks and spells — drain, block/result flags, status auras (Poison 0x17, Protect 0x0E,
  Shell 0x0D, Reflect 0x0F, Regen 0x0C, …, each with an underwater variant), weapon element auras
  (0x3C–0x3F), death patterns, reflect bounce, landing splashes;
- **system** (`dat_et/et_ffx.bin`, always resident): battle start, per-model tint/extra;
- **a model's own effect data** (`[%s]EffectData`, chr+0x4C): **normal-attack sparks are picked by the
  attacker's battle script from its own model's data** (or battle common), not by weapon, element
  or critical in exe code; plus bound effects 4–7 of every model (`op_et_bindeff_all` — the likely
  bulk of the continuous ~25–70 draws/frame: monster glows, flames).

No code path derives a resident effNo from the spell or command id: a spell's own impact is inside its
DLL, and the resident effects a spell causes come from the shared per-hit result path.

**Attribution (decompiled, measured 2026-11-01):** instances are 0x100-byte units in the world's pool
(`*(world+0x20)`, worlds at `0x012A40C0[w]`). Every world-0 effect starts as a **root** created by
`FUN_007fd7f0(file, group, effNo, ownerKey)`; its pointer is in `DAT_012a12f8` after the call. Roots
spawn **children** (the particles that actually draw), which hold their parent's pool index at +0x1C
(0 on a root) and copy +0x14 owner, +0x18 anchor chr, +0x1E file slot, but not the id at +0x1A
(effNo<<8 on a root, a 0x8000+ serial on a child). The VFX key does *not* carry the unit. The unit
being processed is known instead: the two per-unit passes `FUN_0080cc00` (context `DAT_012a12fc`) and
`FUN_0080bd50` (context from the scratch stack) keep it at ctx+0x220. So the probe labels each root at
spawn (hook) and walks a drawing unit's +0x1C chain to its root.

Measured in a bsil05 battle (two monsters, two party attacks): **every battle-effect draw labelled**,
e.g. each monster's model effect 4 (its continuous glow, `model#13 eff 04`), battle-common effNo 0x2A
on the hit monster (measured 2026-11-03: the enemy's death, its pyreflies, not a hit burst; every
attack in these tests killed), effNo 0x08/0x09 from a file that is not in the model
registry (most likely the attacking party member's own effect file: party models' effect files are
not where the registry's +0x08 points; unresolved), and system effNo 0x18 per model (tint). One small
root (96 draws in 5 s) was created before the hook saw it. Key < 0 roots (each file's base unit,
sub-effects launched by the ET opcode `FUN_0080aca0`) are labelled by the hook, which the unit fields
alone could not do.

### 4. Event / overlay effects (OEF2)

Cutscene effects (`op_oef2_set` 0x7E3B70, 64-slot owner table at 0x11A04C0). Same engine (decompiled;
its draws going through the VFX objects is inferred, not measured). **Out of v1**
(cutscenes are probably just mirrored, undecided): v1 replaces level effects, spells and resident battle
effects only.

## What a modder replaces (recommendation)

Grounded in the three owner systems above and in how effect mods usually work: they replace the
**definition** the engine looks up; the ones that work add a **scope layer** so a shared definition
doesn't change everywhere by surprise, and live **"what is playing now" discovery** decides usability
more than anything else. Static ID spreadsheets go stale.

### Level effects: rules list fp entries, written per definition

Parsed from all 433 room files (`mapout.vpa`, MAP1 section 10; matches the live bsil05 table exactly):
274 rooms have fp data, 5,630 entries, 2,773 programs.

- **Programs are room-local composites with no names.** A program is a tree of emitters that can
  draw several meshes and sprites; its index means nothing outside the room. In bsil05 one "look"
  spans several programs: the mist (13888 flipbook) is programs 1, 2, 6, 9 across 30 entries; the
  waterfall sheets are three mesh programs (0, 4, 7), one per fall.
- **ID and group are script switches, not art groupings.** G is 0 for 70% of entries and means
  "toggle together for a story state" where used. Nothing in the data says "this is the waterfall";
  that grouping is spatial.
- **FFX has no notion of a recurring effect** — every room ships its own copy, so recurrence has to
  be recovered by content (measured below).
- bsil05 also carries a **lens flare** (program 11, `pppKeLns*`), a suppress-only candidate.

**Exact definition key, measured** across all rooms. The key is the program's bytes with every room-local reference replaced by a digest
of what it points to, and authoring noise removed:

- Replaced by content digest: shape, model and vertex-set indices (per behaviour field offsets read
  from the loader; one per keyframe), and texture addresses. The PC game finds an HD texture by
  (TBP, PSM) only, so TBP/CBP/CSA are cleared and the texture's pixel hash substituted. Textures come
  from the room's `fp/tex` folder or the resident `dat_et/bat_eff/et_tex` set; 18,297 of 18,494
  references resolve (the rest are three rooms that ship no HD fp textures).
- Removed as noise: node header +0x04/+0x08 (never read; +0x08 holds uninitialised editor memory),
  work-block words no behaviour reads, model section offsets, bytes after a model packet's end marker.
- Result: 2,773 programs give **2,223 keys; 149 appear in more than one room** (63 without the noise
  removal). Reach: 2,074 keys in one room, 108 in two, 20 in three, then a long tail; the top three
  reach 87, 85 and 82 rooms.
- **Not too strict.** Of 180 loose looks (behaviour chain + texture pixels) in more than one room,
  143 still split, and what separates them is real: colour and scale keyframes, keyframe counts and
  times, lifetimes, different meshes. A recoloured fire is a different key, as intended.
- **bsil05**: the waterfall sheets (0/4/7), mist (1/2/6/9) and every other program 0–12 are
  bsil05-only. **Programs 13–15 are the save sphere** (confirmed: bsil05 has one;
  live, its entry 48 runs bound to an actor, presumably the sphere's): shell meshes with the marbled caustic texture, a
  point light with sparkles, and a ground glow. The
  trio sits on script-ID'd entries in 80 rooms (two spheres in 7), one variant in three rooms. It
  is the case global rules are for: one rule replaces the save sphere everywhere.

So an effect that is used once gets no table of its own:

- **One table. A rule lists fp entries** (room, entry index): FFX's own identity for an effect it runs,
  as shapes are named by cluster and shape (players never dump, and nothing ships a
  computed list). The definition (the exact key above) is an authoring grouping only: equal keys mean the
  same effect, a recoloured variant is a different one, and the FFX Effects tab writes every room's entries
  of a definition into the rule. Nothing at play time computes or reads a definition.
- **One rule kind, many keys** (a macro adds all instances, and
  individual ones can still be set). A rule lists (room, entry) keys from any rooms. Rules stack as actor
  replacements do: every enabled rule listing a key spawns its own stand-in there.
  The tab's shared row is the macro for all the definition's keys, a room row for that room's. Its stand-in
  picker is a checklist, as an actor's Replaced By, for every effect kind: ticking a
  stand-in adds the keys to the definition's enabled rule spawning it, else a new rule, and unticking takes
  them out of it, the keys it held left hiding. Hide only moves the keys into one rule that only hides, and
  FFX's effect takes them out of every rule. Rules left with no keys go. Definitions in fewer than 5 rooms
  have no shared row, so only room rows.
- **Deferred: keys under FFX file mods** (a "support FFX mods" pass). The mod reads the map
  file and fp textures through Fahrenheit's file loader, which applies other Fahrenheit mods' file
  replacements, so a mod that replaces an effect's texture or map file changes its key and rules for it stop
  matching. Draw-time texture injectors (UnX, ReShade) don't affect keys. Fix when needed: read the original
  bytes from `data/FFX_Data.vbf` directly; keys computed without file mods are already those, so existing rules
  keep matching.
- **The mod still receives (level, entry index)** — UE5 resolves rules against the current room's
  table and publishes the entries to skip, so the wire and the runtime state are unchanged.
- **Authoring**: in the FFX Proxies import, one proxy per entry at its authored transform, labelled
  by kind from its behaviour chain (mesh sheet `DrawMdl*`, sprite field `DrawShapeField`, lens flare
  `KeLns*`, rain `pppDrawRain`, light `FpPointLight`) and texture, with "select same effect" helpers
  and the reach count.

### Spells: magic id, one replacement with phases

- Key: the **magic id** (command animation id), global like actor models. It applies to whoever casts
  it: Yuna's Fira and a monster's Water both ran the same state machine. A command has two candidate
  ids (alternate/underwater), so a modder targeting "Fire" may need both — a naming table hides that.
- A spell's rules each spawn one stand-in per target, which hears the phases START → HIT → FINISH plus caster
  and targets, rather than separate cast/projectile/impact slots: FFX's DLL is one effect, suppressed
  whole.
- **Replacing a spell does not touch resident effects** — they are keyed by the hit's result, not the spell.

#### How a spell places itself (measured 2026-11-02)

A magic DLL has no world origin. It asks the exe for positions through the api table at `0x00C64CE8`
(`InitMagicPRX` stores the table pointer in a DLL global) and composes its own matrices from them.
Static scan of all 581 `magicFiles/FFX/*.dll` (calls through the table, by offset):

| api | exe function | returns | DLLs |
|---|---|---|---|
| 0x2A0 | `0x788DE0` | caster chr id (handle & 0xFF) | 338 |
| 0x368 | `0x7B7090` | target chr id list (chr+0xD40) | 333 |
| 0x35C | `0x795080` | a chr's actor (model) pointer | 268 |
| 0x418 | `0x82AC90` | actor root position (actor+0xC..0x14) | 335 |
| 0x534 | `0x82ACE0` | actor yaw | 290 |
| 0x430 | `0x8354F0` | **model point N** of an actor (actor+0x524 + N*0x10) | 287 |
| 0x364 | `0x7956E0` | chr live position: actor root, or the parent's model point when mounted (chr+0x43F parent, +0x441 point) | 175 |
| 0x5B8 | `0x794C20` | chr centre: live position raised by half the body height (skipped when chr+0x505 is set) | 117 |
| 0x84C | `0x7948E0` | chr home (formation) position, plus flying height chr+0x534 | 121 |
| 0x488 | `0x795720` | chr+0x3A0 vector (body size, I: height is model factor * chr+0x3A4) | 120 |
| 0x964 | `0x794D20` | chr yaw | 118 |
| 0x3FC | `0x796150` | sets a chr's position (spells move characters) | 176 |
| 0x4A0 | `0x796660` | shows/hides a chr | 215 |

- **Model points** (`FUN_008350F0`, every frame from the character pass): up to 22 per actor (0-21),
  authored per model in CHRDATA section 2 (container +0x20 records, +0x24 count; 16-byte records: u16
  point | flags 0xC000, s16 bone, f32 x3 offset). Each is the bone's world position (bone pose actor+0x328
  + bone*0x160, times the actor matrix +0x1D0), plus the offset when flag 0x4000. Unset points fall back
  to point 0, then actor+0x200 (`FUN_008354F0`). The same pass derives a body centre (+0x694, from points
  1/7/8), a top (+0x6B4, point 0) and spans (+0x510/+0x514). Point 22 lands on +0x684, which the same pass
  overwrites, so it is dead.
- **What each point is** (measured 2026-11-02: all 859 CHRDATA files' tables, rest-pose bone positions,
  and the exe's own constant-index callers). One numbering across pc, npc, mon, sum, wep and obj; left/right
  as the character faces (-z forward, +x left):

  | point | is | exe uses it for |
  |---|---|---|
  | 0 | root, on the ground | every unset point's fallback |
  | 1 | top of the head: 9's bone offset up to the model's top (+20 cm on Tidus) | body centre (with 7/8); a marker 2 units above it (`FUN_007950B0`) |
  | 2 | face front (mouth); monsters: head bone, other offset | ground-to-face height (`FUN_0092E110`) |
  | 3 | chest / neck; monsters: body (= 16/17 on 298 of 323) | |
  | 4, 5 | left, right hand (pc, npc; 34 monsters) | |
  | 6 | waist | moves a chr onto another's waist (`FUN_0078D680`) |
  | 7, 8 | left, right foot, offset 10-20 cm down to the sole on most party models | body centre; ground checks (`FUN_008338D0`) |
  | 9 | the head's own bone, no offset | head look-at pivot and target (`FUN_008348D0`) |
  | 10 | waist (= 6 almost always) | |
  | 11, 12 / 21, 22 | right, left eye (c1xx facial models only) | 11 in `FUN_007B78C0` |
  | 13 | a bone of the head's 3-6 cm above 9, inside the skull (measured 2026-12-06; not the top of the head) | |
  | 14 | weapon hand: on the party, a weapon bone off the hand that clips move (away with a thrown weapon); FFX attaches party weapons here (= 5 on every npc) | |
  | 15 | armor: on the party, the left forearm 15-25 cm toward the wrist (Lulu's left hand), where FFX hangs the party's armor; a stand-in gives it as `FFX_Armor` (= 4 on every npc) | |
  | 16, 17 | effect centre: chest on party models, body on monsters | one effect-program instruction places its piece at 16 (`FUN_00804270`, mode 0); other instructions and weapon trails (the weapon's own points) place elsewhere |
  | 19, 20 | right, left shoulder | body facing for the look-at |

  Party c1xx models (facial rigs) define no 16/17, so there those fall back to point 0. In battle Yuna has
  her own Effect Centre (measured 2026-11-03: Cure is magic 108, cast on herself), so battles use the
  models that define it. A chr's battle
  screen anchor (cursor, `FUN_0079F290`) is the point named by its own chr+0xDF9.
- **Settled (2026-12-05): FFX's own effects stay aimed at FFX's own models.** Replacements don't retarget
  vanilla spells, battle effects, weapon trails, the cursor or damage numbers. Why: a spell asks api 0x430
  for a point during the FFX update, before UE5 poses the replacement for it, so the retargeted socket for
  that update doesn't exist yet. Every route only predicts it (FFX's bone times a one-update-old offset;
  sampling the clip a frame ahead, which misses clip changes and anim-graph layers). Shifting captured draws in UE5
  can't work either: a draw has no participant, arcs aren't rigid, and which point each piece rides is the
  effect's own. Replacement effects aim themselves at the replacement's FFX_<Point> sockets.
- **Weapons:** a weapon actor attaches to its owner's bone, not a point
  (actor+0x19C owner, +0x1A0 bone, scale +0x1B4, offset +0x1A4..+0x1AC; Tidus's w007 rides bone 50, his
  points 5/14), so FFX's weapon effects follow FFX's hand, not the replacement's.
- **Spells' point use** (immediate arguments to api 0x430 across all DLLs): 17 in 141 DLLs, 16 in 72, 6 in
  72, 11/5/14/12/1/4 in a handful; 233 calls pass a value read from data.
- **Fira (magic 82)**: point 17 (effect centre) three times plus two from data, targets' live, centred and
  home positions, actor root and yaw, body size.
- The math between those inputs and a particle (offsets, arcs, interpolation, per-part motion) is the
  DLL's own, in DLL memory. Per-part world matrices may be reachable through `_pppRunPart` (exe
  `0x712250`, api 0xB20: sets the current part in `0x0230FFE4`; part +0x30 object list, objects +0x50 world
  matrix) — inferred, not measured.

### Resident battle effects: (source, effNo)

- **Battle-common effNos are global and nameable** from FFX's own tables (status auras, element auras,
  drain, death, reflect): hit sparks are separate.
- **Model-sourced effects belong to the model** (its attack sparks, its glows). They key as
  (model, role, effNo). A party member's effect data is their weapon file's, so their effects belong to the
  equipped weapon model (`chr/wep/wNNN`). Replacing an actor does not hide its model's effects (auto-hide was
  dropped); the modder picks them in the FFX Effects tab.

### Discovery (the part that decides usability)

1. A live effect list in the UE5 editor: every owner playing now (room/entry/program/kind, magic id,
   source/effNo + owner chr) with the rule currently applied to it; click to isolate or highlight.
2. A recent list for short battle effects, which are gone before anyone can click them.
3. Human names are a dev-side mapping (like motion names), community-editable, never the key.

## Contract

Same shape as the ReplacementMap (`ffx-replacement-map.md`), and the same rule: replacing hides the
asset **in UE5 only**; FFX keeps simulating and drawing it.

| what | direction |
|---|---|
| effect state: fp table snapshot per tick (state, matrix, colour, binding), spell events (start/hit/finish, caster, targets) | mod → UE5, unconditional |
| per-draw owner on the captured effect stream | mod → UE5, unconditional |
| suppression set (fp entries per level, magic ids, later effNos) | UE5 → mod |

The mod-side work is the **owner join**: the owner is known on the game thread (VFX object
creation/update), the D3D draw happens on Phyre's render thread through a shared ring buffer whose
offsets are assigned on the render thread, so no pure-data join can be published from the game thread.

The join (decompiled; **measured working** 2026-11-01, see [PoC status](#poc-status)): Phyre's render thread (`FUN_00616010`) replays records that
`renderMeshInstance` (0x5B9A90) queued; for dynamic meshes it calls `FUN_00498500` (`__thiscall`, six
stack args `ctx, dmi, segment, streams, indexBlock, flag`), which issues the segment's `DrawIndexed`
**synchronously inside the call**. For VFX geometry `dmi` is a `ClassDynamicMeshInstance` (vtable
0xB44128) whose +0xC is the owning `VFXDynamicGeometry` (vtable 0xB47E40) — the same object
`graphicVFXCreate` registers under its key. So:

- game thread: map VFX object → owner at create/update, publish immutably (the
  `MeshGeometryIdentity` frozen-set pattern);
- render thread: hook `FUN_00498500`, resolve the owner of `dmi` for the duration of the call; the
  nested DrawIndexed hook (same thread, inside the call) reads it.

This is call-nesting on one thread, not draw-order correlation. Known hazard: VFX objects come from a
pool of 3000 and recycle, and the render thread draws a frame behind the game thread, so a recycled
object can draw one frame under its new owner.

**Decided: the mod skips suppressed owners at capture.** A fully replaced scene must
leave the mirror pipe idle — no capture, no transfer, no UE5 work. Tagging every draw and dropping
replaced ones in UE5 was rejected. Tier 3 below is therefore an explicit per-replacement opt-in that
keeps streaming only that owner.

The cost has to be zero **by construction**, not by a later tuning pass: the skip sits in the
render-thread segment hook, before FFX sets up the draw. The hook marks the segment's draw suppressed:
our capture skips it, and with FFX's display off (the default, `NativeDrawGate`) the draw is dropped
before it reaches the driver, as suppressed shapes are, so a replaced effect costs no FFX GPU time
either. With FFX_UE5_NATIVE_DISPLAY=1 FFX still draws it natively. Fixed per-frame capture work (pack,
publish) must likewise run only when something is left to capture.

The hooks themselves run every frame whether rules exist or not, so each one resolves its FFX call once and
keeps the delegate: making an `FhCallHandle` resolves the address and takes Fahrenheit's call-table lock, about
3 us. Harness 2026-11-10 (probe, since removed), bsil05 field and an Ultima battle on bsil05_a: chaining the VFX
update hook through a new handle cost 0.13 ms a frame with no rules; recording owners with update tracking on
cost 0.25 ms a frame on the field and 0.76 ms in the battle, 0.006 and 0.014 ms once the lookup was resolved
once. Rebuilding the published owner table stayed under 0.06 ms a frame (about 400 entries), with or without rules.

## Subscription tiers (what a replacement can listen to)

| tier | gets | example |
|---|---|---|
| 0 placed | nothing; suppression only, art lives in the room's level | static waterfall: sheets + flow material + Niagara mist, hand-placed |
| 1 spawned | a spawned actor per live owner instance, a handle, lifecycle events | ambient fire that starts/stops with the script; a spell that plays per cast |
| 2 state | pull: world transform (incl. bone binding), colour, run state; spells: caster/target handles, phase, ticks since start | spell projectile from caster to each target, impact on HIT |
| 3 particles (opt-in, deferred) | FFX's own captured particle geometry for that owner (positions, tints, UVs) as a Niagara feed; keeps that owner's capture alive | keep FFX's choreography, re-skin the look |

Tier 0 reuses the existing `Replacements` workflow almost unchanged. Tiers 1–2 mirror the actor stand-ins
(spawn per instance, opaque handles, pull API, the spawned class narrows itself). Tier 3 needs the
draw-owner join and a GPU-side feed (render target or custom Niagara data interface — Niagara has no
stock DI that reads an existing RHI buffer; NDC/array DI are CPU-upload).

## UE5 side (as built)

- **ReplacementMap**: `LevelEffectReplacements` (fp entries, see above), `SpellReplacements` (magic id),
  `BattleEffectReplacements` (source, model, role, effNo). Each names a Replaced By actor class, as an
  actor replacement does, or none to only hide. Rules stack, as actor replacements do: every enabled rule
  matching an effect spawns its own stand-in, side by side, and none outranks another. `UFFXReplacementSubsystem`
  indexes each family's rules by key at every publish (`FFXEffectRules`, `TFFXEffectRules`); the mod's suppression
  state, the hubs and the FFX Effects tab all read that one index. The tab's edits (`FFXRuleEdits.h`) run through
  `UFFXReplacementSubsystem::EditMap`, which saves and publishes when one changed the map.
- **Spawning**: `UFFXLevelEffectStandInSpawner`, `UFFXSpellHub` and `UFFXBattleEffectHub` (world subsystems, play worlds only).
  The first asks `UFFXLevelSubsystem` for the room's effects and publishes those a rule lists to `UFFXEffectRegistry`; the hubs
  read their channel each tick and publish every live effect. All spawn a stand-in per live
  instance and rule matching it (`TFFXEffectStandIns::Keep`), and retire it when FFX's effect ends or the rule
  changes. They never place or drive a stand-in (the map says "spawn this", the spawned thing
  queries its own state).
- **Query API, as `UFFXActorSubsystem`'s**: `UFFXEffectRegistry` holds those effects by
  `FFFXEffectHandle` (stops resolving when FFX's effect ends), as FFX's own data: `FFFXEffectState` is the
  `FFFXEffectContext` (family, instance, the characters with every model point, the family's details: for a level
  effect its `UFFXLevelEffect`) and every hit so far. Spells and battle effects carry no position of their
  own; whoever reads them picks a character's point. Lookups: `GetBoundEffect(Actor)`, `GetBoundState(Actor)` (a spell stand-in's DrawnOn is its target),
  `GetState(Handle)`,
  `FindLevelEffect(LevelEffect)`, `GetSpells(MagicId)`, `GetBattleEffects(Source, EffNo)`, `GetStandIns(Handle)`.
- **Stand-in contract, as actor replacement's**: every stand-in is an actor, only spawned (at the world origin),
  bound and retired. It opts in with components that read the registry in TG_PostUpdateWork, after the hubs tick
  (`FTickableGameObject::TickObjects` runs before that group, so they read the same tick's state):
  `UFFXEffectPlacementComponent` puts it on the effect from Begin Play on (its own Anchor point for spells and
  battle effects), `UFFXEffectNiagaraComponent` plays the actor's Niagara components (Auto Activate ones start once
  placed, every one gets the effect's user parameters each tick), `UFFXEffectStateComponent` broadcasts On Started,
  On Updated and On Hit. A Niagara stand-in is an actor Blueprint with a Niagara component, Effect Placement and
  Effect Niagara (composition, as actors; no stand-in base class). FFX stays authoritative: the
  effect's end retires the actor, never a duration. Retiring (`FFXStandInRetirement`, shared with actors' stand-ins)
  destroys it at once unless a component implements `IFFXRetiringComponent`; Effect Niagara stops its systems
  emitting and the actor goes once their live particles have. `UFFXEffectHitBurstComponent` (Effect Hit Burst)
  bursts a Niagara system at each hit it hears on Effect State.
- **Authoring**: Dump FFX writes the catalogs; the FFX Effects tab lists them and sets each row's rule; FFX Proxies
  places a marker per fp entry, and selecting one shows its row.

## Open questions

1. How this joins the mod/pack extension model being designed in parallel: multiple packs replacing the
   same magic id, effNo or fp entry hit the same merge question actor replacements deferred.

## Implementation status (v1: level effects, spells and battle effects, suppressed or spawned)

Built 2026-11-01 (level effect suppression) and 2026-11-02 (level effect tier 1 spawning, spells). Level effect
replacement is keyed by fp entry (room, entry), its rules written per definition; spell replacement is global and keyed by magic id. A rule
either only hides the effect (stand-in art hand-placed in the room's level, as for static shapes) or names
an actor class that UE5 spawns wherever a matching effect plays. Battle effects, from the
battle common file or a model's own effect data, are built the same way. Tier 2 state reaches stand-ins
(`UFFXEffectRegistry` and the effect components); tier 3 (FFX's particles as a feed) is not built. Stand-ins follow FFX's own scale, with
no rule scale (settled): a modder sizes a stand-in against FFX's effect in the game.

- **Definitions, computed by Dump FFX only** (`src/Effects/LevelEffectKey/`, porting the key rather
  than shipping a generated table; never at play time): `LevelEffectKeyReader` computes each fp entry's definition
  key from FFX's own files: the level's map file through `sceOpen` (`CdFiles`), and its HD fp textures through the
  VBF, listed by the folder's `fp/tex/TexList.txt` as FFX lists them (`FUN_00670fe0` -> `FUN_00671300`, which
  opens each name in `fp/tex/D3D11/`; the resident set is `yonishi_data/dat_et/bat_eff/et_tex/tex/`).
  Three rooms' map files are missing from FFX's CD file name table, so FFX cannot load them and the catalog
  lacks them (`map/azit/azit02`, `map/ikai/ikai02`, `map/mcfr/mcfr10`).
  Cost per level: bsil05 16-283 ms, znkd06 97-381 ms, which is why play time never reads them.
- **Catalog**: Dump FFX writes `extract/effects/level_effects.json` (`LevelEffectCatalogReader`, every map file
  in FFX's CD name table, about 4-7 s): each level's entries by definition, and each definition with its kind label,
  reach and levels. The level extract reads the same catalog on its first request, for the proxies' reach.
  An enabled rule listing no entries (one written before entries existed) logs an error at any publish: it replaces
  nothing until set again in the tab. Rules key on (level, entry), so a definition no level has matches nothing and
  needs no check of its own.
  The FFX Effects tab's Level effects section lists it: definitions in 5 or more rooms, then rooms and battle
  maps by area, one row per definition per room with the fp entries using it; see One rule kind above.
  Battle maps (`btlmap/<area>/<name>`, the same MAP1 format) are in it too: 43 of 58 have fp data, 280 entries,
  124 definitions, none shared with a room (bsil05_a: 9 entries, 8 programs, all its own). `pppFpLoop` reads the same globals (`DAT_019138a0`,
  `*0xD2C258`) whichever map loaded section 10 (`FUN_009093b0` -> `FpInit`), so the mod needs no battle case.
  Measured (harness, bsil05 battle, mod only, a suppression snapshot of bsil05_a's 8 definitions written to the
  channel by hand): `btlmap/bsil/bsil05_a: 9 of 9 level effects suppressed`, every entry running with a matrix at
  its authored position and scale, and `map/bsil/bsil05: 1 of 51` again after the battle. Leaving a battle, FFX
  loads the room's table a few updates before the level name changes back (about 200 ms, measured 2026-11-09);
  that load is asynchronous (`FUN_00909a20`), and the CD path it writes to `0x1934EE8` names the room until the
  level name catches up, so the mod names the room by it while it is set (`AsyncMapLoad`). The room walks and save
  loads measured went through the synchronous loader (`FUN_009093b0`), which empties the table first and changes
  it with the level name; `FUN_00909a20`'s field map callers (module 0x13) were not seen. Measured with the
  editor (harness 2026-11-09, temporary FountainLightweight rules on bsil05_a's 8 definitions, captures
  `20261109-0418*`): all 9 stand-ins spawned on entering the battle and retired when it ended, with no mismatch
  error.
- **Mod**:
  - `EffectOwnership` maps VFX objects to their owner on the game thread: an fp entry, the loaded
    magic id while the magic DLL runs, or the battle effect whose unit is running (see Battle effects below). Creation is always
    tracked, because the waterfall sheets are created once and never updated; updates are tracked
    only while rules exist or an effect is on an actor's bone.
  - `EffectDrawScope` hooks the render-thread segment call and flags draws of suppressed entries, spells and
    battle effects.
  - `SceneDrawCapture` skips flagged draws.
  - `LevelEffectRoom` names the loaded room and its fp entry count; it reads no file. Known gap: nothing checks that
    FFX's live fp table belongs to the named level. The synchronous loader empties the table as the level changes and
    the asynchronous one is named by `AsyncMapLoad`, but an asynchronous switch between rooms with the same entry
    count would keep the old room's matrices for entries FFX hasn't run yet.
  - `LevelEffectSuppression` takes the loaded room's entries from the rules' (room, entry) pairs.
  - `ffx.suppression` carries the level effect entries by room. Level payload v3 carries the
    room's entries (index, definition, reach, script ID, transform, kind, models).
  - `LevelEffectPlacement` hooks `FUN_00728ac0`, which pppFpLoop calls per entry to compute its world
    matrix into `g_pppWorldMtx` (bone and map-part bindings included), and keeps every entry's
    matrix. Run state comes from `FpPart+0` (-0x1000 stopped, >= 0 start-delay countdown,
    other negative running) and `FpBind` flag 0x10 (hidden).
  - `LevelEffectPublisher` sends every entry of the room each game update on `ffx.level.effects`, replaced or not: run state,
    matrix (FFX field space, y down) and what it is bound to. `UFFXLevelSubsystem::GetEffects` serves each as a `UFFXLevelEffect`; the
    FFX Effects tab lights the rows of running entries from it through the catalog.
  - `ffx.suppression` carries the replaced magic ids. `SpellCastReader`
    reads every battle character whose effect state is Start/Hit/Finish, with its cast counter and
    targets; `SpellCastChannel` (`FFX_UE5_Spells`, layout 6) publishes every playing cast with its caster,
    targets and hits, and the same per-chr character table as the battle effect channel
    (`BattleCharacterLayout`: actor slot, render matrix, 22 model points from `ModelPointReader`, weapon look,
    elements and body). A magic DLL applies its hits through api 0x3BC, which is `FUN_0078d980` with the
    caster as attacker (decompiled 2026-12-05), so `EffectHitAttribution`'s `FUN_0078f060` hook gives a hit to
    the cast its attacker is playing (`SpellCastHits`), as well as to any battle effect it belongs to.
  - `EffectReplacement` groups all of the above for `SceneDrawCapture`.
- **UE5**:
  - `LevelEffectReplacements` (definition, (room, entry) keys, name, enabled) in the
    ReplacementMap, published with the shapes.
  - Effect proxies (billboards tagged `FFXLevelEffect`, `fp:N`, `def:<hex>`, `kind:…`) come from the
    FFX Proxies import.
  - Selecting a proxy shows its row in the FFX Effects tab, which sets the rule.
  - A rule's `ReplacedBy` (actor class) names its stand-in.
    `UFFXLevelEffectStandInSpawner` spawns one per rule and (level, entry) while the entry runs and has a
    matrix (the stand-in's placement follows it: `FieldPointMatrix` conjugation, FFX position, rotation and
    authored scale), and retires it when the entry stops, hides, leaves the channel (room change,
    battle) or its rule changes. A retired stand-in's Effect Niagara lets its particles finish.
  - `SpellReplacements` (magic id = the `magic_NNNN` file number, name, ReplacedBy, enabled). `UFFXSpellHub`
    spawns one stand-in per rule and (caster, cast counter, target) while the cast plays, bound to that target
    (no Place On or Start At; a stand-in waits for the Hit phase itself), whose point its
    placement follows as FFX computes it (rotation and scale from the render matrix), and retires it when the cast ends or its rule changes. On a participant shown by a UE5
    actor, each point sits at the actor's `FFX_<Point>` socket (`FFXPointSockets::PlaceAtSockets`), else at FFX's.
    All three families share `TFFXEffectStandIns`.
  - **Spell catalog (Dump FFX):** `extract/effects/spells.json` (`SpellCatalogReader`), read by the FFX Effects
    tab's Spells section. Every magic id the kernel item, command, monmagic1 and monmagic2 files name as
    `anim_1`/`anim_2` (read through `MsGetComData`; their pointers `0xD2A940/2C/30/34`, loaded by
    `FUN_00781d40`), named by those commands, grouped Commands > Items > Monsters, and every
    `magicFiles/FFX/magic_NNNN.dll` no command names (NoCommand). The file number is the magic id in decimal
    (`FUN_009da320`: `magic_%04d` of `0xC64CA0`); a magic id with no file is listed unresolved.
- **Measured** (bsil05, harness, captures `ffx-game-harness/run/captures/20261101-1809*`): adding the
  three waterfall sheet definitions to the map published them, and the mod logged
  `map/bsil/bsil05: 3 of 51 level effects suppressed`. The sheet left UE5's view while FFX kept
  drawing it, and it came back when the rule was cleared.
- **Measured, spawning** (harness, 2026-11-02, captures `20261102-0129*`/`0131*`/`0135*`): FountainLightweight
  on the three waterfall sheets and on save sphere program 13 (`1b6a630d696d1193`):
  - bsil05: the sheet stand-ins landed exactly where they had been hand-placed from the table's
    positions. The far sheet (entry 16) spawned only once the camera came near, because FFX culls
    distant anonymous entries before computing their matrix.
  - A battle retired every stand-in; returning to the field respawned them.
  - Leaving for bsil02 retired them; in bsil01 the same save sphere rule spawned on entry 15 beside the
    sphere's pedestal with nothing placed by hand.
  - The save sphere's entries are authored at scale 0.1 (0.12 for the glow), so its stand-in is a
    tenth of its authored size. A stand-in sees FFX's per-entry scale, whose baseline differs per
    definition (1290 of 2347 are not usually placed at 1). Settled: no rule scale and no
    normalising; the modder sizes the asset against FFX's effect and knows FFX's scale applies.
- **Measured, spells** (harness, 2026-11-02, bsil05 battle): Yuna's Fira (magic 82) with the stock
  `SimpleExplosion`: the stand-in spawned on chr 20 (the targeted monster) at Hit and retired ~2 s later
  at the cast's end; FFX's Fira was gone from UE5. Untested: multi-target spells,
  monster casters, and whether a spell's non-VFX parts (screen flashes, lighting) still show.
- **Battle effects** (`BattleEffectReplacements`: name, Effects, ReplacedBy, enabled). Each of Effects is Source (One model, Battle common), Model (a model path, a weapon
  such as `chr/wep/w007` for a party member), Effect (Hit, Trail or Number) and EffNo (for Number and battle common).
  - **Rule keys:** an effect's rule keys are its number on its model and its role on its model (battle common has
    only the first). The mod hides the effect when any enabled rule lists one, and UE5 spawns every such rule's
    stand-in, once per rule. Keys are `Source << 16 | Role << 12 | EffNo`, source 0xFFFF battle common
    (`BattleEffectKey.cs`, `FFXBattleEffectKey.h`).
  - **Every model is a tab macro** (the wildcard in the map becomes a UI macro), as a level effect's
    shared row is: an Every model row (Hit, Trail, bound effects 4-7) lists that role or number on every model with a
    row for it, so ticking a stand-in there writes all their keys into one rule. A model's row sets only its own key:
    ticking adds it to the enabled rule of its every-model row spawning that stand-in, else a new rule (`FFXBattleEffectRuleEdits`,
    sharing `TFFXKeyListRuleEdits` with level effects; spell and actor rules share `TFFXOneKeyRuleEdits`). A model missing from the catalog when the row was set is not
    covered until it is set again.
  - **Roles:** Trail when the root's owner key's top byte is 0x30 (`FUN_007fc9b0` starts trails with
    `((serial + 0x300000) << 8) + chr`); Hit when effNo equals the drawing chr's `+0xE0E` (its hit number, 8
    unless its battle script sets property 170). Death (battle common, chr `+0xE10/+0xE11`, property 226) is
    not a role yet.
  - **Catalog (Dump FFX):** `extract/effects/battle_effects.json`, read by the FFX Effects tab. Every
    model's Hit, Trail and bound effects 4-7; every weapon look (a model with a `battle/wep/wNNNN.bin`) named
    from kernel `w_name` through `MsWeaponName`, grouped by owner; every monster named from kernel
    monster1-3 (`FUN_007844c0` loads them into `0x0112CA6C/70/74`, element = MonStats), under its own model,
    with what its battle script plays (linear atel decode of its `battle/mon` file's section 1: own-effect
    calls 0x7017/0x7062/0x7082, hit property 170, death 226, battle common 0x70E5/0x70E6); every number of
    each weapon look's and monster model's effect data that does something; battle common numbers named from
    FFX's status aura tables (`0xC423E8` permanent, `0xC42420` extra, `0xC42464` temporal: normal,
    underwater, 0, flags), the numbers its code plays, and the rest of its own table (CD module 0x0D file 7,
    loaded whole by `FUN_0079e6a0`); every aeon (battle chr 8-17) under its own model, named by
    `TOGetSaveChrName`; and what each encounter's (`battle/btl`) script plays on its monsters (0x70D3/0x70D4)
    or from battle common. Party models (`chr/pc`) have no effect data of their own, so the party's bound
    effects are their weapon look's numbers 4-7. The tab adds effects seen playing
    (`Saved/FFXBridge/SeenBattleEffects.json`).
  - **Battle characters 7-17 (Seymour, the aeons):** model `DAT_00c423a0[chr]` (`FUN_0079a440`: chr 0-7 ->
    party models 1-8, chr 8-17 -> 0x3001-0x3004, 0x3006-0x300B). `FUN_00784120` loads CD module 0x28's file
    (party, from the weapon) or module 0x2B's file chr - 7 as "wep_data"; `FUN_00784000` sets chr+0x4C to its
    section 2 when it has one, otherwise `FUN_00793670` sets the model's own effect data. Module 0x2B's file
    0 is `battle/wep/w0071` (measured 2026-11-07), the only one of w0071, w0081 ... w0171 with a section 2 (24
    numbers), so the aeons play from their `chr/sum` models and Seymour from w0071, while the mod keys him by
    his equipped weapon's model (unresolved). These files are not weapon looks: armour in kernel `w_name`
    names model 0x4047 too, which once filed w0071 under Yuna's rings. Measured: the aeons' tables (s002:
    118 numbers, s004: 164) all end at once except 4 and 8 (the Magus sisters: 8 only); their attacks are
    spells, outside this catalog.
  - **Encounters (`battle/btl/NAME/NAME.bin`):** section 0 is the atel script chunk, section 2 the monster
    list: u16 monster ids (0x1000 | index) from +0x0C to the section's end (8 slots, 4 in a few), 0xFFFF
    empty. Battle characters 0x14-0x1B are the slots in that order; a target 0x1000 | n means every monster
    with that id (`FUN_00794330`). Offline: 0x70D3 (20, 0, 12/13) in kino02_00, kino03_10 (Sinspawn Gui, 17
    numbers) and zzzz02_80 (Ultima Buster, 17), and 0x70E6 battle common 59 in system_01; no constant hit or
    death sets.
  - **A monster's model is its own number:** `FUN_0079a440` sets chr+4 (the model `FUN_007839b0` loads)
    to `0x1000 | index`; MonStats `model_idx` only goes to chr+8 (`FUN_0079b4f0`). Of the 48 monsters whose
    scripts play own numbers, 47 fit their own model's table and 43 their stats model's. Monsters with no
    `chr/mon/mNNN` of their own (m000, m201, m203-206, m275, and m347-360, whose stats name the aeon model
    0x300B) are listed unresolved, and so are m329 Zu, m330 Sand Worm and m333 Bashura, whose own models
    have no effect data while their scripts play numbers (their stats name the originals' models; where
    their effects play from is open). Confirmed live: a Dingo (m009, stats 0x100A) plays its glow as model
    0x1009.
  - A monster model's effect data is its `.chr`'s CHRDATA section 10 to the file's end (`FUN_00825ee0`
    reads `+0x60`; `FUN_00825760` copies it as `[name]EffectData`; `FUN_00793670` sets it as chr+0x4C via
    the actor's model block); a weapon's is its `battle/wep` file's second section (`FUN_00784000`).
  - **Effect data numbers (OEF2):** header at `file + file[0xF]` (`FUN_007e3e30` -> `FUN_007e3b70`
    relocates); header +0x04 the group table, +0x42 its count. `FUN_007fd7f0(file, group, effNo, owner)`
    reads group `g`'s table (`FUN_007e3810(file, 1, g)`), then self-relative i32 entry `effNo`. Own numbers
    are always group 0 (script calls 0x7017 kind 7, 0x7062 kind 8, 0x7082 kind 1, 0x70D3/0x70D4 the same on a
    target: `FUN_0079eb10` -> `FUN_007fc2e0`). The table ends where its first program starts: 12 numbers
    for most models, 16 or more for monsters with own attacks (m118: 16). A program whose first word's
    opcode (`word & 0x1FF`, handlers at `0xC48EC8`) is 0x00 (frees the unit, `FUN_0080c3f0`) or 0x7F
    (reports done, then frees, `FUN_0080c490`) does nothing and is left out. Atel call table: `0xC42628`,
    16 bytes per call id `0x7000 + i`, handler at +0xC.
  - Mod: `BattleEffectTracker` hooks the ET root spawn (`FUN_007fd7f0`) and labels every root with its
    `BattleEffectKey` (source, effNo) and an instance number. The source is the battle common file, or the
    model whose own effect data the file is: party members' are found only at battle Chr +0x4C (with
    the model id at Chr +0x4), monsters' also in the loaded models' block table (`0x023C8D00`, 40 x 300
    bytes, +0 model id, +0x124 the copied `[name]EffectData`). Any other file (not the system file) is
    reported once and not followed. It hooks `FUN_0080bd50` for the second pass's context. A root is
    live while unit +0 is non-zero, +0x1C is 0 and +0x1A still holds its id. The character is taken
    from the units that create the effect's VFX objects (+0x18), not the root's: the root holds whoever
    started it (for an enemy's death, the attacker). An effect is published only once it has drawn.
    `EffectOwnership` attributes a VFX object to the battle effect whose unit is running (walking
    children to their root), and `EffectDrawScope` skips the replaced ones. `BattleEffectChannel`
    (`FFX_UE5_BattleEffects`, layout 9, 64 effects) publishes every live one with its source,
    effNo and the chr it is drawn on, placed by the per-chr character table the spell channel shares
    (`BattleCharacterLayout`). `ffx.suppression` carries the packed keys the enabled rules list (see
    Rule keys above).
  - UE5: `UFFXBattleEffectHub` spawns one stand-in per instance and rule covering it, bound to the character it is
    drawn on, and retires it when the effect ends. `ffx.BattleEffects.Log 1` logs every
    battle effect once as it starts (file, effNo, character, attacker, weapon, targets, replaced or not) and
    each hit it applies.
  - **What an FFX battle effect knows (decompiled 2026-11-07)**, and what stand-ins get of it:
    - Owner slot: unit +0x14 (u16) indexes `0x012A4100` (0x200 x 0x20, `FUN_007feba0` fills it on an owner
      key's first use): +0 key, +8 target count, +0x10 up to 8 targets (`FUN_007b7090`: the attacker's command
      targets, front line first; effect number 0x88-0x8F: `FUN_007b7170`, a target once per hit), +0x18 the
      attacker (`FUN_00788de0`, the key's low byte), +0x1C file slot. A negative key gets chr 0 for both
      (treated as none); a key with a high nibble (trails, actor keys) gets the actor's chr for both. The spawn
      anchors a unit (+0x18) on targets[0], or the attacker when that is 0xFF.
    - Hits: ET op 0x22 (`FUN_00815d90`) calls `FUN_0078d980(attacker, target code, flag)`, which resolves the
      target through `FUN_00794330` and per chr calls `FUN_0078f060(attacker, command serial, chr, out, flags)`
      (cdecl; returns bit 1 when it applied a hit). The target's hit records: 2 blocks of 0x2D8 at chr+0x774
      (+0 next hit, +1 hit count, +2 attacker, +3 command serial; hits of 0x2C from +0x18: +0 reaction for
      `FUN_0078ca20`, +1 outcome, +0x18 damage mask, +0x20/+0x24/+0x28 the amounts). Decompiled 2026-12-05:
      `FUN_007892e0` takes a block (`FUN_0078d040`) per target of a command and `FUN_00789740` fills its hits with
      `FUN_0078e630`. Outcome is `FUN_0078c640`: 0 landed, 1 missed (`FUN_0078a890` evasion roll, or a failed status
      roll; popup 3, "Miss"), 2 immune (gravity immunity `FUN_0078ad80`, every element taken by a Nul status
      `FUN_0078bfb0`, status immunity; popup 4). Damage mask: bits 0-2 HP/MP/CTB, 0x20 halved by Shell (magical, class
      2, `FUN_0078adc0`), 0x40 halved by Protect (physical, class 1, `FUN_0078ad40`), 0x80 HP damage at least the
      target's overkill threshold (ChrRam +0x64; party members' is 0, so not published), 0x100 critical
      (`FUN_00789690`, doubled; debug flags never_crit/always_crit). Amounts are clamped to +-9999 or +-99999; a
      negative one heals (absorbed element, cures). Entry +0 is the reaction motion (`FUN_0078c270`: 5 a damage flinch, 3 and
      4 the no-flinch physical/magical variants (chr+0x447), 6 or 5 a critical, 1 an evade, other small numbers for
      status-only hits); FFX plays it, so it is not published. A death (`FUN_0078c740`) sets chr+0xDCC, the killer chr+0xDEE, and chr+0xF5F
      when the killing blow's accumulated damage passed the overkill threshold (popup 5, "Overkill");
      `FUN_0078d530` clears it. Op 0xA2 sub1
      branches on a hit's reaction == 1. `FUN_0078d980` has other callers: a normal attack's hit is applied by
      `FUN_007b7680` (attack hit frame), which first starts the hit effect (`FUN_0079eba0(attacker, 0,
      chr+0xE0E, 1)`, unless the result is 0/1/0x11) and then applies to every chr (`FUN_0078d980(attacker,
      0xFFFFFFFB, 0)`); a second pass with flags 0x400 applies nothing. So the tracker gives a hit to the effect
      running, or else to every followed effect started that update whose owner is that attacker and whose targets
      include it (an older one, such as a status aura, may keep its owner slot). Rechecked (harness, bsil05_a,
      2026-11-09, the battle effect channel read directly): Yuna's hit on chr 20 (HP 260) and Tidus's on chr 21
      (HP 7068) each went to their hit effect (effNo 8) alone, not the trail or the monsters' glows.
    - **Measured** (harness, bsil05, 2026-11-07, `ffx.BattleEffects.Log 1`): Yuna's attack: trail w016 effNo 9
      on chr 1, attacker 1, weapon 0x4010, targets [1]; hit effNo 8 on chr 20, attacker 1, targets [20]; one hit
      on chr 20, reaction 5, HP 271. Tidus's: hit on chr 21, reaction 4, HP 7739 (both killed their target;
      the amounts were not compared with FFX's popup). Monster glows (effNo 4) and enemy deaths (battle common
      42) have the monster itself as attacker; deaths have no targets.
    - Also read by effect ops (survey, mostly decompiled): remaining hits (`FUN_0079a680`), the action's
      requested effect number (`DAT_0112C8E8`), size (max(height, width) / 18), flying (Chr+0x505), hover
      height (+0x534), home position (`FUN_007948e0`), bones and model points, the weapon actor's points, the
      targets' and all combatants' centroid, ground type under the anchor (`FUN_0083d7e0`, 0-9), battle field
      id, random, pad. Ops also write back: show hits (0x22), damage motions (0x56), turn or move the
      attacker (0x72, 0x48), hide characters (0x97), the end notice (0x7F). Replacing hides in UE5 only, so
      FFX still does all of these on its own timing.
    - Mod: `BattleEffectOwnerReader`, `BattleCharacterReader` (weapon look as the tracker keys it, ChrRam
      elem_wpn) and the tracker's `FUN_0078f060` hook (the hit to apply is read before the call; a hit counts
      only while one of the followed effects' units runs). Channel layout 5 adds per effect the attacker,
      targets and the newest 8 hits with a running count, and a per-chr table of involved characters.
    - UE5: one stand-in API for every family. `FFFXEffectContext` holds Family, Instance, the drawn-on character,
      attacker, targets and hit count (each character's transform and Battle Effect Centre, weapon look, elements
      and body, `bHasBody`), plus per-family details: `LevelEffect` (the `UFFXLevelEffect`
      itself), `Spell` (magic id, phase), `BattleEffect` (source, role, effNo, copy). `FFFXEffectHit` is a hit.
      A Replaced By actor's `UFFXEffectStateComponent` broadcasts On Started, On Updated every tick and On Hit
      for spells and battle effects alike, whichever family's rule spawned it; spells get the caster as Attacker and
      the cast's targets, and level effects no characters and no hits. `ffx.Spells.Log 1` logs every spell hit. A `UFFXEffectNiagaraComponent` sets its actor's systems' user parameters FFXAttackerPosition,
      FFXTargetPosition, FFXTargetCentre, FFXHasAttacker, FFXTargetCount, FFXHitCount,
      FFXLastHitPosition, FFXLastHitDamage, for battle effects FFXWeaponElements and the trail (FFXTrailStart and the
      rest; the context's `BattleEffect` trail fields for actors), and for spells FFXSpellPhase. FFXTargetCentre and
      FFXTargetCount go by distinct targets: effNo 0x88-0x8F list a target once per hit.
    - Named hits and characters (2026-12-05; spell layout 5, battle effect layout 8): `FFFXEffectHit` has
      `Outcome` (`EFFXHitOutcome` Landed/Missed/Immune), `bCritical`, `bHalvedByProtect`, `bHalvedByShell`
      (spell layout 6 and battle effect layout 9 dropped the raw reaction motion and the battle effect's own copy
      of its character). Each character has `bHasHome`/`HomePosition` (`FUN_007948e0` called by the mod: the
      battle map's position for its group and slot via `FUN_007abfe0`, or the chr+0x3B0 override, plus hover
      height, the api 0x84C point) and `KilledBy`/`bOverkilled` while dead; a death effect's killer is its
      DrawnOn's `KilledBy`. Ground (`FUN_0083d7e0`): an actor in motion type 2 (swimming, actor+0x186) gets 8 or 9
      (actor+0x194 bit 29), otherwise `DAT_01301af8[DAT_01301b00 * 4 + (actor+0x828 >> 9 & 3)]`, a table an atel
      call (`FUN_00a77b30`) fills per room for the walkmesh's four surface kinds; which look each id means is
      still unmapped.
    - Bound level effects: `FpBind` +0 flag 1 binds an entry to a bone of an actor (+4 the
      Actor*, +8 the bone; `FUN_00833c30`), flags 2 and 8 to a map group or part. The mod sends the bound
      actor's slot and the bone; `UFFXLevelEffect::GetBoundActor` is that actor, whose model points come with the actor. `ffx.ShowGameState level` lists the running entries and what each is bound to.
    - A bound level effect follows the body UE5 shows, every UE5 frame. The mod reads the bone (`FUN_00833c30`, field space, axes at
      a thousandth) in the hook on `FUN_00728ac0`, as FFX places the entry on it, and sends it with the entry; it tags each of the entry's
      draws with the entry (`EntryOnBone` in `FFX_UE5_EffectFrames`). `FFXShownBone` gives the world move from that bone to the
      replacement's: onto the bone of that name (`SkeletonNode_<N>`), else by as much as the body's origin is from the
      actor's. Not by `FFX_<Point>`: of the 842 dumped models' 78,267 bones 4,265 have a point. Scripts bind mostly to objects: the save
      sphere above all, and the trials' spheres, Kilika's (klyt10) included, whose bones all rest at the origin. `UFFXLevelEffect::TryGetTransform` has the move in it, so stand-ins follow, and `UFFXEffectStreamSubsystem` moves FFX's
      own draws by it. It only moves, never turns: with the bone's turn in it, the Kilika sphere's glow swung off the sphere as Tidus broke into a run.
    - Body and copies (channel layout 6): per character Height and Width (FUN_007950f0, FUN_00795a20), SizeScale
      max/18 (FUN_00800c10's factor), Flying (Chr+0x505), HoverHeight (Chr+0x534, field y), Ground (FUN_0083d7e0 on
      ET's actor table DAT_012a8100[chr], the id op 0xD4 jumps on; ids unmapped); Niagara gets FFXSizeScale,
      FFXFlying, FFXGround for the drawn-on character. Op 0x5D (FUN_0080af70) spawns a child unit per owner target
      (anchor targets[i], id base + i); the tracker now makes one copy per character an effect draws on (in the order
      first drawn), each its own instance and stand-in with Copy/CopyCount, all sharing the effect's hits.
      Harness 2026-11-08, bsil05: m009 height 11 width 6 size 0.61; m028 (bird) height 24 size 1.33 flying hover -26;
      Yuna height 16.5 size 0.92; ground 1 everywhere there. Every effect seen was copy 0 of 1: no multi-target
      battle effect was played, so more than one copy is not yet seen live. Evrae (hiku15_00, with
      enemy_command_input) plays Poison Breath, Photon Spray and Cid's Guided Missiles as spells 261, 264 and 355, not
      as its model's per-target numbers, so that battle shows no copies either (2026-12-05).
    - **Static walk of the effect programs (2026-11-08):** every handler at 0xC48EC8 read for its length and
      branches (`EffectInstructions`: modes in the word's top nibble, packed operands per set bit of 0xF000 for
      0x0A-0x17/0xD6-0xE0, flag ops 05/2E/2F/3E, threads 26/80, children 32/83/5D, call 03 with one return slot per
      thread at unit+0x20, ground table D4; a mode a handler doesn't handle returns its own pc unyielded, a hang, so
      it is read as broken data). `EffectProgramWalker` follows every reachable instruction from a number's start;
      offline (scratch Python and the C# port agree) every monster model, weapon file and battle common decodes
      with no unknown instruction. Copies per target (op 0x5D mode 0) only in monsters' own attacks: Ultima Weapon
      m099 8, Omega Weapon m100 8, Evrae m119 14 and 15, Sanctuary Keeper m128 9, Spectral Keeper m129 13, Braska's
      Final Aeon m132 8, Sin's fins m136/m137 8, Iron Giant m181 12, Gemini m182-m184 12, Nemesis m276 8, Th'uban
      m282 9, Ironclad m310 12. None in battle common or weapon files, and spells are magic DLLs, so a party
      member's multi-target command never makes copies. Op 0xD4 (ground) appears only in the system file et_ffx.
      The catalog marks these (`drawsPerTarget`, catalog version 2; the FFX Effects tab says "A copy on each
      target"). Battle common is `effect/et_battle/et_battle.bin` (CD module 0x0D file 7, global 7805); its table
      has unused (0) entries between used numbers, which the table reader had taken for its end at 39: it now runs
      to 0x4D (78 numbers, 69 do something).
    - **Which attack plays them (static, 2026-11-08):** own numbers start only from battle scripts (0x7017/0x7062/
      0x7082/0x70D3/0x70D4 all reach `FUN_0079eb10`, the only `FUN_007fc2e0` caller that passes chr+0x4C) or as the
      hit. The hit is chr+0xE0E, property 170 (0xAA; `FUN_007b4b70` case 0xAA), 8 from `FUN_0079c110`; a command
      with no spell file (`anim_1`/`anim_2` 0) plays as its user's motion and its hit frame (`FUN_007b7680`) starts
      the hit on each target. Scripts use commands through 0x700B, 0x705A, 0x7117 (`FUN_007ac9c0`) and 0x7037
      (`FUN_007ac840`), command id last; monster commands are monmagic1 0x4000+ / monmagic2 0x6000+ (`MsGetComData`
      kinds 4/6, tables at 0x0112A930/34). So: the Weapons', Nemesis' and the Fins' 8 and Iron Giant's, Gemini's
      (m182/m184; their scripts set the hit to 12 at start) and Ironclad's 12 are their physical attacks' hits
      (Attack; Ram, Smack; Attack, Reaper; Reppageki, Bushinzan). Sanctuary Keeper 9, Th'uban 9, Spectral Keeper 13
      and Evrae 14 are played by script 0's entries, which test no command (likely run from the attack's motion;
      not traced). Not explained: Evrae 15, Gemini m183 12 (its script uses no command), and which attack lands
      Braska's Final Aeon's 8 (its script sets it, but the commands it uses directly deal no damage). The catalog
      lists a monster whose attacks land a hit as "m182 Gemini (Attack, Reaper)" on its hit entries (the tab's
      tooltip, so the filter finds an attack by name), and adds hit 8 (`DefaultHit`) for monsters whose script uses
      such attacks and sets no hit.
    - `UFFXEffectHitBurstComponent` (Effect Hit Burst, beside Effect State on a stand-in Blueprint): on each hit
      fires `Burst` (default UE's
      DirectionalBurst template) at the target's Battle Effect Centre, local +Z away from the attacker, with
      Int `FFXLastHitDamage`. Harness 2026-11-08, bsil05, a temporary every-model Hit rule: Yuna's and Tidus's
      hits each spawned it on the right monster with the hit's damage; DirectionalBurst follows its
      component's rotation (upright and flipped test bursts sprayed up and down); the burst
      came out of the monster's back.
    - Every effect rule struct and its enums are BlueprintType (field, spell and battle effect rules), so
      editor Python can edit rules; the map class isn't, so Python uses the C++ property names
      (`m.set_editor_property("BattleEffectReplacements", rules)`, which publishes through
      PostEditChangeProperty).
  - **Measured** (harness, 2026-11-03, bsil05 battle, frames `scratchpad burst1`/`burst5`, and
    attacking live):
    - Battle common effNo 42 (0x2A) is an enemy's death (pyreflies). Hidden, the pyreflies were gone
      from UE5; with SimpleExplosion the stand-in sat on the dying monster.
    - A party member's normal attack plays two effects from their own file: effNo 9 on the attacker,
      the weapon trail (the motion blur arc on the blade), and effNo 8 on the target at the hit. Seen
      for Tidus (`chr/pc/c001`) and Yuna (`chr/pc/c002`). With DirectionalBurst on 9 and RadialBurst on 8
      FFX's trail and hit were gone from UE5 and the stand-ins in their place.
    - Each monster plays effNo 4 from its own file while it lives (its glow): m009, m016, m028.
  - A weapon trail's colour, and whether FFX has stretched it, come from FFX: the mod hooks the ribbon sample
    (`0x413480`) and sends the newest points and the unit's colour (+0xC8); the sample `NS_FFXBladeTrail`
    (WeaponAnchors' `BP_FFXWeaponTrail`) draws a ribbon between the points.
  - **Weapon trail points.** Effect instruction 0x85 (`FUN_008139b0`, sub-op 0) reads two point arguments at +4 and
    +6; each update (sub-op 1) it takes the drawn-on chr's weapon actor (`FUN_00795b40(chr, 0)`) and places them with
    `FUN_00805430`: an argument with `0x8000` is that actor's model point (`FUN_00835660`), else its bone. Every
    weapon file with a trail (`battle/wep` w0001-w0007 Tidus, w0011-w0016 Yuna, w0021-w0025 Auron, w0031-w0036
    Kimahri, w0061-w0065 Rikku, w0071 Seymour; checked 2026-12-07 from `FFX_Data.vbf`) runs one from `0x800E` to
    `0x8001`, the weapon model's points 14 and 1: its base partway up the blade (w007: 1 FFX unit above the grip)
    and its tip (13). Rikku's effNo 9 adds two more ribbons, points 4 to 7 and 5 to 8, which only w061 and w064's
    models place; the channel carries one pair, the newest sampled. Wakka's and Lulu's weapons have none.
  - In UE5 a trail runs between the weapon's own points: `FFX_TrailStart` (point 14) and `FFX_TrailEnd` (point 1)
    on the actor showing the weapon FFX holds at the drawn-on character's Weapon Hand (`FFXWeaponTrailPoints`,
    through `FFXPointSockets`). A stand-in weapon authors them as sockets or components; a realized FFX weapon
    (`AFFXRealizedWeapon`) gets them as components from its model's point table (FXSK carries it). The context's
    `TrailStart`/`TrailEnd` take them at each FFX update, and `UFFXEffectNiagaraComponent` reads them again every
    UE5 frame for `FFXTrailStart` and the rest. A weapon without either point keeps FFX's. `bHasTrail` and the
    colour stay FFX's.
  - **The mirror stalls when the editor is throttled** (seen 2026-11-03, not caused by effects): with the
    editor in the background UE throttles it (0.2 CPU-seconds per 3 s against 7 in front), and the FFX to
    UE5 mirror froze for good (camera, actors and UI stuck while UE5 kept drawing); only restarting the
    play session brought it back. Open.
- **Not yet verified**:
  - The waterfall mist (programs 1/2/6/9, separate definitions) is not part of the measured rule.
- With FFX's display off (main's `NativeDrawGate`), a suppressed effect's draw is dropped before the driver,
  as a suppressed shape's is: `SceneDrawCapture` marks it suppressed when the segment hook says it belongs
  to a suppressed owner. Measured (harness 2026-11-10, bsil05, a temporary hide-only save sphere rule, probe since
  removed): the gate skipped 8 more draws a frame while the rule was on, none drawn or kept for stream output, and
  went back to the room's suppressed shapes alone when it was removed.

## Not yet tested live

- Level effects:
  - The waterfall mist (programs 1/2/6/9) as a rule.
- Spells:
  - Whether a replaced spell's non-VFX parts (screen flashes, lighting) still show in UE5.
- Battle effects:
  - A battle common effect whose units draw on more than one character.
  - The other party members' attack effNos (Tidus, Yuna and Lulu are seen).
  - A replaced spell's caster or target whose own file effects play alongside it.
  - More than one copy per target (a monster's own multi-target attack, e.g. Ultima Weapon).

Seen working (harness 2026-11-09, bsil05_a battles, temporary rules added from editor Python, logs in the editor's
`FinalFantasyX.log`, captures `20261109-0418*`/`0421*`):
- Spells: NulShock (magic 140) put one stand-in on each of its three targets and retired all three at the
  cast's end; Tidus (a UE5 actor) logged the no-point-mapping error once. The Water Flan (chr 21) casting Water
  (magic 80) on Lulu spawned on her. Scan (magic 20) with Place On Caster, Start At Hit, Anchor Head spawned on
  Yuna at Head; turning the rule off mid-cast retired it; re-enabling it with Anchor Right Foot respawned the
  running cast at Right Foot, and the next cast used Right Foot (measured with Anchor on the rule, before stand-ins
  placed themselves; Place On and Start At were dropped 2026-11-19).
- Battle effects: every model effNo 4 (the glow) spawned on m028 and m016; turning the rule off retired both
  (measured with every model as a rule key, before it became a tab macro).
  NulShock leaves battle common effNo 18 on each party member for as long as the status lasts: a rule added
  mid-battle spawned on all three at once and they retired at the battle's end. Battle common effNo 30 is the
  cast start glow on the caster. Lulu's attack (`chr/wep/w056`) plays only effNo 8 on the target, no trail.
  A monster's physical attack on the party was dropped from the tally (it takes the same hit path
  as the party's). The Dingo and Water Flan attacked Tidus and missed, and a miss plays no hit effect.

Seen working (harness 2026-11-10, bsil05 and bsil05_a, temporary rules from editor Python with
the hit burst stand-in as Replaced By, a temporary log on the stand-in events):
- The one stand-in interface for every family: the save sphere's stand-in got Started with Family LevelEffect,
  level, entry 48 and its definition, and Ended when a battle began and again after it. Yuna's Fira (magic 82)
  got Started at the hit on chr 20 with her as Attacker, one target, Phase Hit, and Ended at Phase Finish
  (measured with a Start At Hit rule and the stand-in class's own events, before Effect State; a stand-in now
  exists from the cast's start and has no Ended event: it is retired).
- Then, two enabled spawning rules for one magic id logged an error and spawned neither; rules stack since
  2026-11-17, each spawning its own.

## PoC findings

From the retired probe (`EffectOwnershipProbeModule`):

- **Measured**: fp table dump with live state and transforms; per-owner VFX attribution on the game
  thread (fp entry / magic id / other); spell state transitions with caster, targets and magic id.
- **Measured, and the wrong model**: forcing `graphicVFXSetVisible(…, 0)` from the hooks did not hide
  the waterfall in FFX's window, and hiding in FFX was never the goal — removed from the probe.
- **Measured, the render-thread join** (logs `20261101_173110` and the run after it). The probe counts
  draws with an effect pixel shader by the owner scoped in the `FUN_00498500` hook:
  - **Field, bsil05**: every effect-shader draw is issued inside the hook (`outside-segment` never
    appears) and every VFX draw resolves to its fp entry — including entries 0 and 4, whose objects
    are created at load and never updated. One draw per object per tick (150 per 150-tick window).
  - The only unresolved bucket is geometry vtable 0xB47E9C = `MenuDynamicGeometry` (RTTI), FFX's UI
    renderer reusing effect pixel blobs, ~30 draws/frame. Not effects; the capture's vertex-shader
    gate already keeps UI out.
  - **Battle**: a monster (chr 0x15) casting Water (magic `0050`) on Tidus: 2,561 effect draws attributed
    to `magic 0050` in the 150-tick window of the cast; same state machine as Yuna's Fira.
  - **Battle, resident effects** (log `20261101_224716`): the former `other` bucket is gone. Every
    battle-effect draw resolves to (source, effNo, anchor chr) through the ET spawn hook and the
    per-unit pass contexts — see [Resident battle effects](#3-resident-battle-effects-other). Open:
    naming the party members' own effect files (they are not in the model registry).
