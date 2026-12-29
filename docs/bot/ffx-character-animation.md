# FFX Character Animation

Replaced FFX actors play FFX's own clips, retargeted live onto any skeletal mesh (a MetaHuman, say).
Everything comes from the user's install at runtime; no FFX data ships.

## Design

Event-driven clip playback with a live retarget, **not** pose streaming:

- The mod publishes each clip the moment FFX starts it, and mirrors the motion banks and skeletons FFX
  holds into shared memory.
- UE5 decodes the clips itself, plays them on its own clock with its own blending, and runs the IK
  retarget processor every frame.

Ruled out:

- **Pose streaming** of FFX's per-frame palette: inherits FFX's frame timing, no UE5-side blending.
- **Retarget-at-load** into target-space pose arrays: a library per target body, and the retargeter's
  live ops and edits are lost.
- **Hidden source `USkeletalMeshComponent`** (GASP pattern): a geometry-free mesh evaluates no bones.
- **`ERetargetSourceMode::SourcePosePin`**: source and target skeletons must match
  (`AnimNode_RetargetPoseFromMesh.cpp:138`).
- **Phyre animation clusters**: FFX characters load none.

## Engine facts

Verified against UE 5.8 source. These decide the design; re-check on engine upgrade.

- **The retarget processor takes skeletal meshes as parameters.** `FRetargetSkeleton::Initialize`
  (`IKRetargetProcessor.cpp:162`) builds bone names and parents from the passed mesh's
  `GetRefSkeleton()`, not the rig's cached copy.
- **It runs per frame, outside any component.** `ScaleSourcePose`, then `RunRetargeter` with a
  global-space source pose (`IKRetargetProcessor.h:393-395`). `FAnimNode_RetargetPoseFromMesh` is a thin
  wrapper around it.
- **A geometry-free mesh on a component evaluates no bones** (`SkeletalMeshComponent.cpp:2210-2216`).
- **Swapping the skeleton is supported** (`IKRigSkeleton.h:15-25`) if it has every bone the rig names
  with matching parents; ref pose and proportions may differ.
- **Chains come from `RetargetDefinition`**, not the cached skeleton (`IKRetargetProcessor.cpp:965`). The
  source rig's `FIKRigSkeleton` is never read on the source path.
- **The rig hard-references its preview mesh** (`IKRigSkeleton.h:52`) and serializes `BoneNames`,
  `ParentIndices` and `RefPoseGlobal`, so a rig authored on FFX's skeleton carries FFX's bind pose.
- **No sanctioned runtime rig construction**: `UIKRigController` is editor-only.
- **Retarget poses are name-keyed deltas** (`FIKRetargetPose`), portable across meshes with the same bone
  names.
- **The runtime mesh needs a `USkeleton`**: `PelvisMotionOp.cpp:111` and `IKRetargetProcessor.cpp:1131`
  dereference it unchecked.
- **Scale is discarded** before retargeting; bake it into translations.
- **Runtime `UAnimSequence` authoring is editor-only**, so live clips stay raw pose arrays.
- **`FTransform` asserts fatally on NaN / unnormalized input in editor builds**; `FFFXPoseValidator`
  checks each stage first.

## FFX's motion system

VAs are the October 2026 exe, image base `0x400000`.

### Evaluator

Per frame, `Ch_CalcMain` (`0x832E10`) walks the actor table (`DAT_023c44e4`, stride `0x880`) and calls
`FUN_00838c90(actor, …)`:

- **Clock**: `actor+0x740`, 8.8 fixed-point frames, advanced by `(+0x754 × +0x750 >> 8) × +0x7E0 / 0x1E00`.
  `+0x71C` end frame, `+0x720` loop offset, `+0x724` loop mode.
- **Decode**: `FUN_008393c0` steps every channel stream to the current frame (`FUN_008394d0`), rewinding
  via `FUN_008398f0`. Fractional frames interpolate (`FUN_00839e00` linear, `FUN_00839e80` angles).
- **Blend**: `FUN_008395b0(actor, n)` moves each channel toward its decoded target by `1/n`; `n` is
  `actor+0x752`, decremented per frame down to 1. **FFX crossfades motions itself.**
- **Apply**: `FUN_00838f70` → `FUN_00838280` writes each bone (`actor+0x328`, stride `0x160`): Euler XYZ
  `+0xE4`, translation `+0xF4`, scale `+0x104`.
- **Palette**: `FUN_00832760` builds parent-local matrices and calls `SetSkeletonMatrices` (`0x63BE60`).
  Local = `S · Rx · Ry · Rz`, translation in row 3 (row vectors); world = `local · parentWorld`. Bones with
  a constraint (`bone+0xCC` non-zero, `FUN_00833960`) get `world · inverse(parentWorld)` after adjustment.
  Angles are `value / 4096` turns; translation `value × chr factor`; scale `value / 4096`.

Verified 2026-10-17 against `SetSkeletonMatrices` captures of c001: frames outside a motion change match
a decoded clip frame to < 1e-3; one clip frame advances per game frame; palette slot N is clip bone N
(`SkeletonNode_N`).

Channel state is at `actor+0x748`: per bone 9 channels × `0x2C` (rx ry rz tx ty tz sx sy sz):

| Offset | Meaning |
|---|---|
| `+0x00` | next channel |
| `+0x05` | angle flag |
| `+0x06` | remaining run length |
| `+0x08` / `+0x0C` | stream start / cursor |
| `+0x14` / `+0x16` / `+0x18` | delta, value, previous value (s16) |
| `+0x1C` / `+0x20` | decoded target, blended current (float) |
| `+0x28` | dirty flag |

**Stream encoding** (`FUN_008394d0`), an s16 integrated from per-frame deltas:

- `0xxxxxxx`: delta = sign-extended 7 bits
- `10nnnnnn`: keep the current delta for `n` more frames
- `11xxxxxx yyyyyyyy`: delta = sign-extended 14 bits, `(y << 6) | x`
- each frame `value += delta`

### Motion data

Verified live 2026-10-17 (39 MSEQs, every play range ends on its clip's frame count, rate `0x1E00`).

`CharacterMotionId` is `model << 16 | sequence id`. `MsSetMotion` (`0x7AB360`) only queues a request to
an event-script worker; the actor side starts at `FUN_00837ac0(actor, motionId)`.

**Registration**: motion files load per `(model, group)` (`FUN_00836870` → `FUN_008406f0(2, group << 16 | model)`):

- `FUN_00836c90` "SG:Add MGRP": 50-slot table at `0x13011E0`, relocates the file.
- `FUN_00836d30` "SG:AddMseq": 100-slot table at `0x1300A08`, stride `0x14`: `+0x00` MSEQ, `+0x04` model
  id, `+0x08` next MSEQ of the model, `+0x0C` next model, `+0x10` owning MGRP. Walking it lists every
  loaded motion.

**MGRP** (self-relocating; `+0x00` holds its original base): `+0x04` MSEQ count, `+0x0C` MSEQ array
(stride `0x14`).

**MSEQ**: `+0x04` model id, `+0x08` sequence count, `+0x0A` clip count, `+0x0C` sequence entries (`0x10`
each: `+0x00` motion id, `+0x0C` script), `+0x10` clip entries (`0x10` each: `+0x08` frame-marker table,
`+0x0C` clip record).

**Motion id** (`FUN_00837ac0`): high 16 bits model, low 16 the sequence. Another model's id resolves
through a borrowed-motion table (`actor+0x1C4` → `+0x10C`/`+0x114`). MSEQ → `actor+0x710`, script →
`+0x714`.

**Sequence script** (`FUN_00837900`):

| Op | Size | Meaning |
|---|---|---|
| 0 | 1 | end |
| 1 | 9 | play clip `s16@+1`, loop mode `s16@+3`, marker `s16@+5` to marker `s16@+7` |
| 2 | 1 | wait for clip end |
| 3 | 3 | wait `s16@+1` frames |
| 4 | 3 | jump to the motion's own label `s16@+1`: sequence entry `+0x08` holds an s16 table of offsets from its script |
| 5 | 1 | stop |
| 6 | 3 | wait until `actor+0x737 >= s16@+1` |

When the loop mode is not 1, the end marker is extended by one frame.

**Clip record** (`FUN_00839b80`, `FUN_00839980`), self-contained, decodable whole from offset 0:

| Offset | Meaning |
|---|---|
| `+0x00` | frame count (s16) |
| `+0x02` | bone count (s16), clamped to the skeleton's |
| `+0x04` | rate (s16), `0x1E00` nominal |
| `+0x06` | extra track count, data at `+0x10`; meaning unknown |
| `+0x08` | offset to channel-type bits: u32 pairs, 2 bits per channel |
| `+0x0C` | offset to s16 data, consumed in channel order |

Channels run bone-major, 9 per bone. Types: `0` constant 0, `1` constant 1.0, `2` one s16 constant, `3`
stream (an s16 byte length, then the delta stream; value and delta start at 0). m4001's `g1` clip 0 has
no channel bits (offset 0).

### Motion events

Verified live 2026-10-19. The actor array has its count at `0x23C44E0`, its base at `0x23C44E4`, `0x880`
bytes per actor, enabled byte at `+0x02`. Set-motion writes:

| Actor offset | Meaning |
|---|---|
| `+0x72C` | global motion id |
| `+0x70C` / `+0x710` / `+0x714` | sequence entry, MSEQ, script |
| `+0x73A` | blend frames: 4 by default; a pending `+0x73C` overrides it |
| `+0x73E` | 1 until the motion's first clip has started (`FUN_00837900` op 1 clears it) |
| `+0x7ED` | 1 when the motion id is not in a loaded MSEQ |

Blend frames vary per call: 4 runs, 3 attacks, 6 turns, 0 (hard cut) for a motion chained from the
previous one. At battle start party members briefly show `cNNN_stand` until the battle bank loads.

### Clip starts

Verified live 2026-10-19 with a hook on `FUN_00839b80(actor, record, loopMode, start << 8, end << 8)`
(cdecl, plain `RET`; called by script op 1 and four direct callers). It writes:

| Actor offset | Meaning |
|---|---|
| `+0x718` / `+0x71C` / `+0x720` | start, end − 1, length (frame << 8) |
| `+0x724` | loop mode; a pending `+0x726` overrides the caller's |
| `+0x740` | position, reset to start |
| `+0x752` | blend countdown: `+0x73A`, or 1 when that is 0 |
| `+0x728` | 1 while playing |

An end of `-0x100` means the clip's frame count. This is the event UE5 consumes: it fires a tick before a
motion poll would, and also catches restarts. **Loop mode 0 is cyclic, 1 is play-once.** **Clip indices are
per MSEQ**, so the event must name the bank.

### Bank identity

`SG:Add MGRP` is `FUN_00836c90(mgrp, kind, group, owner)` (cdecl):

| Kind | Loader | Group | Owner |
|---|---|---|---|
| 0 | `FUN_00836870`: resource `(2, group << 16 \| model)` | 0 field, 1 battle | model |
| 1 | `FUN_00837650(n)`, `[EventMotionGroup n]`, multi-model | `n` | 0 |
| 2 | `FUN_0079ccf0` `"regmot"`, loaded once | 0 | 0 |

The event group's file index is `room * 0x12 + 3 + n` with the room from `SaveData.current_room_id`
(`0x112CA90`), so a kind 1 bank is only unique with its room. The registration hook records
`(kind, model, group, room)`. MGRP addresses are reused across loads, so identity is recorded at every
registration. One motion can come from two banks (battle start plays `m0002_regmot` until `m0002_g1` loads).

### Motion files on disk

Verified live 2026-10-20: 17 banks read from disk matched FFX's copies byte for byte. Every bank is a CD
file `(module, index)`, e.g. `chr/pc/c001/mot/resident0.mgrp`.

- **Models**: `FUN_0082a5f0` loads module `0x14` files 0–6 at boot into `DAT_012ffab8[kind]`: an s16 count,
  then each model's number. FFX's list of every model.
- **Kind 0 banks**: module `s16 DAT_00c49660[kind]` (`0x1C..0x22`); each model owns 5 files from its table
  position × 5. File +0 is CHRDATA, files +1.. its MGRPs (base + 1 + group).
- **Kind 1**: module `0xC`, index `room * 0x12 + 3 + n`; size 0 or `0x10` means empty.
- **Kind 2**: module `0x2E`, file 0.
- **Reading**: the CD table at `0x2310C40` (`FUN_0076d0d0`); a module's base is `s16 [DAT_02310c6c + module * 2]`;
  `FUN_00a42c00(base + index)` builds the path. `sceOpen`/`sceClose` go through Phyre's PStreamFile, so
  modded files apply; `sceRead` returns 0, the stream read `FUN_00679800(handle, dst, bytes)` returns the
  count, `FUN_0062f760(handle)` the size.
- **Relocation** (`FUN_00836f70`): every pointer moves by `buffer - base`: `+0x0C`; per MSEQ `+0x0C`,
  `+0x10`; per entry `+0x08`, `+0x0C`.

### Translation factor

`FUN_00838f70` passes `*(*(actor+0x1C4)+0x38) × 0.001` to `FUN_00838280`, which multiplies translation
channels by it × 4096. `FUN_00825ee0` sets `+0x38` from the float at `+0x20` of CHRDATA section 9, or 1.0
without one. 2026-10-22 dump: 837 models 0.01, one 0.1, four 0 (clips never translate).

### Clip relations and held channels

- **Clip start** (`FUN_00839980`) writes `min(clip bones, model bones) × 9` channels and sets each dirty
  flag; later steps write channels only.
- **Apply** copies a channel into its bone only while dirty, so a bone with no channel in the clip keeps
  its last value: rest, or the last clip that drove it. Tidus's field banks carry 118-bone clips, battle
  banks 136.
- **Relations** (`FUN_00837ac0`): a clip's owner is its motion id >> 16. When it isn't the playing model,
  FFX looks the owner up in the model's CHRDATA section 4 and keeps the hit at `actor+0x758`; with no hit
  it doesn't play the clip. Section 4 is a pointer array, one table per source model: s16 source model
  `+0x00`, u16 channel count `+0x02`, u16 bone per clip bone from `+0x08` (`0xFFFF` none). NPCs mostly play
  the 46 shared-skeleton banks (`m6xxx`) this way; n299 plays `m600F`.
- **Rest scale** is an integer divide, so any scale field below 4096 rests at 0, hiding the bone until a
  clip scales it (c101 playing c001's clips leaves bones 105-117 at 0). Held poses keep the zero; the bind
  pose takes such an axis as 1 so it stays invertible (`FChrData::BindableRestLocal`).

Unverified: with `actor+0x196 & 1` clear, `FUN_008395b0` flags every channel, including never-written
zeros.

UE5 mirrors this: `FFFXModelSkeleton::BindClip` gives each joint the clip bone that drives it (one to one
for the model's own clips, through the relation otherwise), and the sampler takes every other joint from a
held pose: rest in the editor, the actor's held pose at runtime.

## Actor placement

Each actor carries its render matrix at `actor+0x1D0`. `FUN_0082ed50` / `FUN_0082fe00` pass
`actor+0x1D0 · diag(1000,1000,1000,1)` to `FUN_0063c3e0`, whose callee `FUN_0066d810` negates x and y (a
180° turn about Z from Y-down gameplay space into Y-up render space). Its translation equals
`chr_pos_vec`, including battle lunges; its basis is a 0.001-scaled yaw (`chr_rotation_rad` + π/2).

### Per-part placement

Verified live 2026-10-22 (16 models): every instance matrix matches the prediction, `m_modeIndex` equals
the part index, every model is version `0x1521`.

**CHRDATA container** (CD file +0, kept whole by `FUN_00825760`): `+0x00` pointer base, `+0x04` section
count, from `+0x10` one `{pointer, count}` per section. `FUN_00825ee0` copies it into the model data at
`actor+0x1C4`: `+0x04` section 0, `+0x38` translation factor, `+0x6C` the container, `+0x110`/`+0x114`
section 4. Some containers have no section 0 (k201, k303, k403).

**Skeleton header** (section 0, `actor+0x1C0`):

| Offset | Meaning |
|---|---|
| `+0x04` | u16 version: part stride `0x18` when `0x830 < v < 0x1314`, else `0x28` |
| `+0x06` | u16 part count |
| `+0x08` | u16 skin record count; records at `+0x14`, `0x0C` each, u16 part index at `+0x02` |
| `+0x0A` | u16 bone count |
| `+0x10` | part table; each part opens with its u16 bone index |
| `+0x1C` | bones, `0x14` each: u16 parent (itself = root), s16 rot xyz (centidegrees), s16 translation xyz (/1000), s16 scale xyz (/4096) |

Bone N is palette slot N. `FUN_00832760` writes each bone's model matrix at `+0x88` = local · parent `+0x88`.

**Placement** (`FUN_0082fe00`): a part is skinned when a skin record names it. If all are, every instance
gets the root. Otherwise each part places, by `FUN_0063c430`, every instance whose PMesh has a segment
with its index as `m_modeIndex`, or else the instance at its list index: skinned parts at the root, rigid
ones at `bone+0x88 · root`. The last part to place an instance wins. So rigid vertices are bone-local.
s031's meshes 1 and 2 are placed by no part.

FFX hides a whole part by a byte at +0x14 of each of its PMeshSegments (`FUN_0063bc80`, when `Ch_ModelSetAlpha`,
`FUN_0082ae30`, sets its alpha to 0). Every actor of the model shares it. Read live in bsil05 (2026-12-18): Auron's part 2
(c003, a spare sleeve and lining) and Rikku's part 1 (c007, a spare arm), while the parts' own alphas (+0x14 of the 0x38
record at `actor+0x1BC`) stayed 1. The looks (`ffx.realized-looks`) carry the byte, and a realized model shows only the segments FFX has
drawn and doesn't hide.

**Attachment**: `actor+0x19C` (an actor) and `+0x1A0` (a bone) set the root to that bone's `+0x88`, scaled
by `+0x1B4`, offset by `+0x1A4..+0x1AC`. Tidus's w007 rides his bone 50. Weapons are rigid or skinned.

## Transport

All shared memory, on the channel API; `UFFXActorSubsystem` is what the rest reads. Nothing has
a fixed capacity: memory is sized to what FFX holds and freed when FFX frees it.

**Generational sections** (`GenerationalSection.cs` / `FFXGenerationalSection`): a section is replaced, never
resized. A fixed 16-byte anchor `{name}` (layout, session, generation) names the current section
`{name}_{session}_{generation}`; the mod frees the one it replaces, and the plugin keeps the previous one
mapped for readers finishing with it. The session is random per game run, so the plugin sees a restart as
`NewSession` and drops everything of the last run.

**`ffx.actors.animation`** (state on the channel API, `ActorAnimation.cs` / `FFXActorClip.h`), filled by
`ActorAnimationPublisher` from `ClipClockHooks` and sent as each update ends: the tick, and for every slot of FFX's actor array
what FFX shows on it: the clip (version, model, clip index, start/end frame, loop
mode, blend frames, motion id, place in the motion, bank key) and the frame of it FFX last decoded (its tick, frame and step, in clip frames).
The place lays the motion's clips end to end, whole, in the order its script first plays them (`MotionTimeline`): the frames
before this clip, and the motion's in all, 0 for a clip that isn't the motion's own. Of 6,217 motions 22 play two clips and
the rest one (2026-12-18, every script in the game's files): mostly blitzball reactions that end with a pass of the idle
(`tidu_bz_dmg1`), and a few starts that lead into a loop (`wakk_bze_swimstart0`).
The clip-start hook only queues a clip; it reaches the record in the update FFX first decodes it. `ClipClockHooks` hooks FFX's per-actor animation update
`FUN_00838c90` and the clip decode inside it, `FUN_008393c0`: the decode reads the clock at `actor+0x740`, and the
step is how far the update moved the clock after it. The step carries the actor's speed `actor+0x750` (battle sets
it in `FUN_0078ac20`: haste ×2, slow ×½, petrify and threaten 0) times the clip's `actor+0x754`. Once FFX allocates another actor array
(`ActorArray.Allocation`, for each room) the slots start with no clips; versions count on, so none repeats. The tick increments at each game update's PreUpdate. State, not events, so UE5 can
join at any update.

Each record also carries the actor's **babble**, FFX's random jaw flap on an actor its script marks as talking
(`actor+0x4D4`). `FUN_008344f0` turns the jaw joint (model point 13) to its rest plus the flap angle (`actor+0x4DC`,
tenths of a degree, 0 to 6.9) about the model's jaw axis, after the clip decode, so it overrides the clip; once the flag
clears the jaw eases shut. Once the update has ended (`GameUpdate.Ended`) the record takes just the flag (`ActorTalking`); UE5 flaps its own mouths. `BabbleStartHooks`
adds the **babble site**, the script call that turned the flag on, as `{event or battle}/{offset in its script's code}`,
e.g. `mtgz0200/24465`: the name is in the script chunk, and the thread's `pc` stands on the call while the command runs
(its storage argument is the thread + 0x2C). The calls are `Ch_076` (the script's own actor), `Ch_07E` (another),
`Btl_110` and `Btl_122`. The scripts are fixed data on disc, so a site is the same every time: 9,037 of them over the
397 events, nearly all one per spoken line, with or without a voice, plus the battles'. The log prints each as it starts.

**Stores** on the channel API (`SendStore`, kept by `MirrorStoreWriter.cs` / `FFXMirrorStoreReader`, layout 3): each payload its
own section `{store}_{session}_p{id}`, listed by key in a directory that is a generational section, replaced whole on
each `Commit` and read without a seqlock. A withdrawn payload is freed once a directory no longer lists it.

- `ffx.motion-banks` (`MotionBankMirror.cs` / `FFXMotionBankMirror`): the banks in FFX's 100-slot MSEQ table, each
  bank's motion ids and clip records, as FFX holds them, under its bank key while any slot holds it, gathered every
  update and before each clip start is published, and sent with the other channels as the update ends.
- `ffx.skeletons` (`ActorSkeletonMirror.cs` / `FFXActorSkeletonMirror`): a model's FXSK without vertex
  data, from the first update an actor of it is enabled until Fahrenheit's cluster map stops listing its
  asset (polled every 30 updates).

**`ffx.actors`** (state on the channel API, `ActorPlacement.cs` / `FFXActorRecords.h`): once each update ends, every
slot's model, whether it is enabled and drawn, render matrix, attachment, cloth, look, speed, whether it swims and what its
head looks at. UE5 takes it and the animation channel in as they come, on the UE5 frame that selects the update.

**What an actor looks at** (`ActorGaze.cs`): `FUN_008348d0` turns the head each update by the mode at `actor+0x40D`: 1 the
field camera, 2 an actor (its head pivot, model point 9), 3 a point, 4 angles, which are to nothing in particular. The target is
at `actor+0x4C0`, and `chr_neck_mot_target_pct` is 0 while the head is left to the clip.

FFX sizes its actor array per event: `max(36, chunk[0x36] − chunk[0x14] − chunk[0x16] − chunk[0x1C] +
area[+4] + 8)` from the event's script chunk (`FUN_00875510` → `FUN_0083b460` → `FUN_00825670`). Across the
397 extracted events, 341 sit at 36 and the most is 80 (`nagi0000`); `znkd0801`, `nagi0500` and `sins0300`
also exceed 64.

**Playback**: the frame FFX showed this tick, plus its step × the time since the tick × 30, clamped to one tick;
an actor FFX did not update this tick holds its frame. Play-once clips (loop mode 1) hold their last frame; the rest
wrap. A clip starts on the first tick FFX shows it, so one started after the decode waits a tick, as in FFX. On a
switch the clip pose crossfades from the pose shown, per FFX joint, over the record's blend frames (≤ 1 cuts),
stepping once per tick whatever the speed and reaching 1/n on the first shown tick as FFX does.
FFX blends Euler channels, UE5 quaternions: over a Tidus attack the weapon joint stayed within 6.4° and 6.9 cm of
FFX's placement while blending, and exact once blended. After a skipped FFX tick pose and placement can disagree for a tick.

## UE5 runtime

Three public layers:

1. **FFX motion**, profile-free: `UFFXActorPoses::GetMotionLibrary` (one `FFFXMotionClipLibrary` per model),
   `FFFXActorClipPlayer`, `FFFXMotionClipSampler::SampleJointPose` (component space per FFX joint,
   Unreal basis; frames blended parent-relative, then recomposed).
2. **Skeleton profiles**: `FFFXSourcePoseMapper` maps that pose onto a profile's source skeleton.
3. **Poses**: `UFFXActorPoses::MakePoseSource(FfxActor, Profile, Reference)` gives an `FFFXActorPoseSource`; every source
   on one actor shares its `FFFXActorClipFeed`, which catches up once a frame. `FFFXTargetPoseWriter`
   puts a source pose on a target mesh, retargeted or copied by bone name. `UFFXClipAnimInstance` holds the
   pair.

### Actors and their stand-ins

`ActorReplacements` on the ReplacementMap: model (`chr/pc/c001`) → `ReplacedBy` class. Every listed model
is suppressed game-wide; for every FFX actor of it `UFFXActorStandInSpawner` spawns each `ReplacedBy` (none = just delete).
Model paths are `kind << 12 | number` (`FFXModelPath`), kinds from `FUN_00829c90` / `FUN_00829d80`:
0 `pc/c`, 1 `mon/m`, 2 `npc/n`, 3 `sum/s`, 4 `wep/w`, 5 `obj/f`, 6 `skl/k`.

Three world subsystems share the work:

- `UFFXActorSubsystem`, the game state subsystem mods ask, says what FFX's actors are and do. `FFFXActorRoster` gives each
  slot's actor a `UFFXActor`, which answers for itself, and a new one once the slot's model changes or it goes out of use, as
  the channel comes in and so before any event. The subsystem also remembers which stand-ins are on which actor, as the spawner tells it.
- `UFFXActorStandInSpawner` runs on each new update before actors tick. It retires the stand-ins of actors that are gone or whose
  model has other stand-ins now (`FFXStandInRetirement`: destroyed, or once its retiring components such as Effect Niagara have
  wound down), then spawns deferred on every actor it hasn't seen, so a stand-in knows its actor in BeginPlay. A self-destroyed
  one isn't respawned. `OnStandInsReady` then has the placement components and the battle looks follow.
- `UFFXActorPoses` caches each model's motion library while FFX holds the model, a character source (profile skeleton, source
  mesh, pose mapper) per profile and reference stance, and each actor's clip player, and gives the poses. A stand-in that takes
  over from another on the same actor goes on in the pose the actor is in.

Built on that API:

- `FFFXAnimNode_Pose` (the anim graph's FFX Pose node, editor side `UAnimGraphNode_FFXPose` in FFXBridgeEditor):
  plays the clips of the FFX actor the mesh's owner is bound to, through `SourceSkeleton` (default FFX) and
  `Retargeter` (empty copies by bone name). `FFXRetargetSourceCheck` first checks the retargeter's root and
  chain bones exist on the built skeleton, or it logs every miss and holds the ref pose. A model FFX hasn't sent the
  skeleton of yet holds the ref pose until it arrives. `ReferenceModel` (such as c101, the model the retargeter was
  tuned on) has the profile rest every model in that model's stance (`FFXHumanoidRestPose::ConformStance`: spine,
  neck and arm links aimed as its are, fingered hands turned as its are and mitten ones with their forearms, head
  facing as its does), so each model's own lean and arm rest reach the retargeter;
  the editor node measures it from the dev dump when the Animation Blueprint compiles, a compile error when the dump
  can't be read or the reference has no separate fingers, as most NPCs. It then stays stored with the node, so other
  machines need no dump; to measure it again, compile with `ReferenceModel` empty, then with it set. `FFXCollarboneCorrections` adds a saved collarbone angle for a character whose shoulders that stance
  misses (Wakka). In the editor, an FFX Stand-In's data validation
  (`FFXStandInAnimationCheck`) runs the same check for each dumped model it claims, on every mesh whose Animation
  Blueprint has FFX Pose. Templates: `/Game/FFX/Animation/ABP_FFXMetaHuman` (Humanoid profile,
  `IK_FFX_Humanoid_Retargeter`, FFX Pose -> FFX Hands On Item IK -> FFX Weapon Grip) and `ABP_FFXModel` (FFX's own skeleton).
- **Motion replacement**: a mod's *FFX Motion Set* (`UFFXMotionSet`) lists rows of a motion key (`c001_1093`: the
  motion's model and sequence number) and the Animation Sequence or Composite FFX Pose plays in its place. `FFXMotionReplacements`
  merges the sets, the mod listed last in `loadorder` winning each motion, in every bank holding it. A room's own
  event banks (`m0001_room240_emg0`) often carry copies of a shared motion. 163 of 6111 ids have different clips in
  different banks, 87 of them by more than 1°, mostly blitzball moves (2026-12-09 dump); one row replaces all versions.
  `FFXMotionAnimationPreloader` loads the
  animations a motion bank needs in the background when FFX loads the bank, and lets them go with it.
  `FFFXMotionAnimationPlayer`, one per FFX Pose node, picks the animation as each of the motion's clips starts and
  samples it at FFX's frame in the whole motion, f/30 s, so FFX's clips and the animation's needn't be split alike. A clip
  that carries the animation straight on starts no fade; one still running goes on from the pose shown, over the new
  clip's blend. Nothing loads on the game thread: an animation still loading, as a character's
  first one after a room or battle loads can be, goes to the front of the queue and the body holds its pose until then, or
  its rest pose when it has shown none. While FFX loops the whole motion endlessly (loop mode 0), as the field run, walk
  and stand do, the animation loops at its own length instead, moved on by FFX's steps, which FFX scales to how fast
  the actor walks. FFX's battle idle is no such loop: it strings 28-frame clips (`idle1`, `idle2`) together in no
  fixed order, each played once, so their replacements follow its frames. Its skeleton needn't be the mesh's: UE plays
  it by bone name and adjusts for the two rest poses (`FSkeletonRemapping`). A switch from or to an animation fades
  from the pose last shown, each bone against its parent as FFX blends and each curve, by FFX's blend weight
  (`FFFXPoseCrossfade`); switches between FFX's clips keep the clip player's own crossfade. The animation is the whole
  performance: it moves `weapon_r` itself, and FFX Pose's `FFXMotionReplaced` curve, 1 while it plays and fading with the
  pose, has FFX Weapon Grip leave the off hand as animated, and FFX Face add only the face curves it lacks. One that never
  moves `weapon_r` holds everything at the grip: right for a weapon, but a sphere sinks into the palm, so one replacing a
  clip FFX also plays with something in the hand (`tidu_stand`) keys the bone out of the palm as FFX does. An animation sharing no bone name with the mesh is refused and FFX's clip
  plays; one following FFX's frame at another length is logged and holds its last frame. `ffx.ShowMotions 1` writes
  each actor's motion, its frame and its length over it, with the animation its body plays.
- `FFFXAnimNode_Face` (FFX Face, editor side `UAnimGraphNode_FFXFace`): its Source pose, or a MetaHuman face's reference
  pose with none, carrying the expression curves of the bound actor's close-up face. A Copy Pose From Mesh of the body, Copy
  Curves on, as Source brings a replacing animation's face curves. `FFFXFaceRig` finds the face joints by their rest
  offsets, `FFFXFaceCurves` reads each spot's move from the model's neutral (`MetaHumanFaceRest()`, written by
  `ue5-tools/face-calibration`), and `FFFXFaceSolver` finds the curves that move the MetaHuman's face the same way,
  measured once from its RigLogic. Models with no calibration hold still. While the
  actor talks, `FFFXBabbleFlap` opens and shuts `jawOpen` at random, on every model; a close-up's clip keeps whatever
  jaw it opens further. A model with no face joints, which FFX blinks by swapping eye pictures, blinks by
  `FFFXRandomBlink` instead; nothing else moves its face. `PreviewClip` plays a dumped clip unbound.

  **FFX's blink** (227 models, none with face joints): CHRDATA's texture section (`+0x20`) holds picture layers, and each
  actor with one (`actor+0x6FC`) has a slot (`actor+0x700`) in the 0x30-stride table at `0x2310000`: its data, its state
  (layers from +0, 0x34 apart) and the picture set chosen. `FUN_0077F360` runs each layer every update. An eye layer plays
  set 2 whatever set is chosen: a random 60 to 149 ticks open (picture 0), then 3 shut (picture 1). Sets 3 and 4 hold the
  eyes shut or open and 0x11 to 0x14 are expressions, chosen by a script (`Ch_078`, `Btl_0E2`) or a clip's event.
- `UFFXActorPlacementComponent`, on a stand-in: each FFX update, moves the root to the FFX actor in the
  shown frame, hidden while FFX doesn't draw it. An actor FFX attaches to another's model point (the mod's
  `ActorAttachments` hooks FFX's attach) is attached by its origin, as FFX attaches its
  model's, to the holder's stand-in where `FFXPointSockets::Find` puts that point (authored, or from FFX Meta Human Points
  below); to sit otherwise it offsets its own components, in its Blueprint or as it plays. A holder without it logs
  once and the actor stays where FFX puts it. An actor FFX detaches (a thrown weapon) stands where FFX puts it again.
  Placement knows nothing of weapons: a weapon, Lulu's doll and a prop FFX puts in a hand all attach the same way.
- `FFXPointSockets::Find`: point N on a stand-in is its `FFX_<Point>` socket or bone, or a component of that name
  (named from `EFFXModelPoint`, so point 14 is `FFX_WeaponHand`); a follower mesh's shared socket resolves to its
  leader. It only looks names up; the character owns its points. The first point of that name it finds wins, as with
  Unreal's own sockets: two of one name across a character's actors (or on one) is the author's to avoid. Placement, the grip node and effects (`PlaceAtSockets`) all ask it.
- FFX's point 14 is a weapon bone of its own off the hand, which FFX's clips move (in the hand, or away with a thrown
  weapon). A stand-in's counterpart is `weapon_r`, a weightless bone right under `hand_r` in its body mesh;
  `FFX_WeaponHand` rides it and the FFX Pose node moves it as FFX's clips move that bone
  (below), so an effect that should follow a thrown weapon aims at the weapon. `FFX_RightHand` rides it too, as FFX has
  point 5 on point 14's bone in 245 of the 251 humanoid models with a point 5: it is where FFX puts what a hand holds (a
  cloister's sphere), and a body without `weapon_r` has no right-hand point.
- FFX's point 15 is where it hangs the party's armor (below); a stand-in's counterpart is `armor_l`, a weightless
  bone under `lowerarm_l` in its body mesh at the armor standard, and `FFX_Armor` rides it.
- Effects: a battle character a stand-in shows has its model points where `FFXPointSockets::Find` puts them, else at
  FFX's.
- FFX's point table is CHRDATA section 2 (container `+0x20` pointer, `+0x24` count; `FUN_008350F0` reads it each
  frame): 16 bytes per point, u16 point (low 14 bits) with flags `0x4000` bone plus offset / `0` and `0x8000` the bone
  itself, u16 bone, then 3 floats of offset scaled like translations. A point a model leaves out falls back to point 0.
  Across c001-c007, c101 and c102, points 10/6 and 17/16 always share a bone and 18 (c001 only) is 4's, so a stand-in
  gives those as `FFX_Waist`, `FFX_BattleEffect` and `FFX_LeftHand` (`FFXModelPoints::NamedAs`); 16 is not
  always 3's (c002, c006 differ) and 21 is a bone beside 11's. 9 and 1 share a bone but 1 is offset up to the top of the
  model, so they keep their own names.
- A weapon model's points share the numbering but not the meaning: on every weapon with a trail, point 14 is the
  trail's base partway up the blade and point 1 its tip (both on bone 0 with an offset, Rikku's claws on bone 3).
  A weapon names them `FFX_TrailStart` and `FFX_TrailEnd` (`FFXPointSockets::ForWeaponPoint`), never
  `FFX_WeaponHand`/`FFX_Head`; nothing reads a weapon's other points. The mod's FXSK carries each model's table
  (`ChrPoint`: point, bone, offset in model units = raw x 10000 / s9[0x0C]^2 x s9[0x20] / 1000, as `FUN_008350f0`
  adds it after scaling the bone's translation by 1000), and a realized weapon's mesh carries those two as
  components on their bones (`UFFXRealizedMeshComponent`). See ffx-effect-replacement.md, Weapon trail points.
- MetaHumans are made in Epic's MetaHuman Creator, from a character asset inside the mod. Opening one there points its
  Assembly folders at the mod (`UFFXMetaHumanAuthoring`, `FFXMetaHumanFolders`), so the mod carries the body and Epic's
  shared files it uses, and nothing lands in the project's Content. Assembling puts all of it on the project's generated
  `/Game/MetaHumans/Common/.../metahuman_base_skel`, Epic's skeleton plus `weapon_r` and `armor_l`, and leaves Epic's plain
  copy out (`FFFXMetaHumanSkeleton`). The two bones are optional, added to the body mesh by hand.
- `UFFXMetaHumanPointsComponent` (FFX Meta Human Points), added by the author to a MetaHuman stand-in, gives it every
  point whose Give box is ticked (all by default; untick one the Blueprint authors itself; 21 has no default), as it
  registers, so in the editor too, where they show as markers (their axes and an orange dot) drawn over the body. Each is a transient component on a bone of the mesh components named `Body` or `Face` (renameable),
  set per point on the component: the bone, a fit (on the bone; straight up to the top or down to the bottom of the
  mesh's reference pose) and an offset in the mesh's reference pose. Defaults: Head at the top of the
  face mesh above `head`, Head Pivot on `head`, Inside Head 5 cm above it, the feet at the soles, the armor point on
  `armor_l`, the weapon hand and the right hand on `weapon_r`, all at zero offset. A body without `weapon_r` gets no
  weapon hand and nothing stands in for it: its weapon stays where FFX puts it and Placement logs the missing
  point; likewise a body without `armor_l` gets no armor point, and its armor stays where FFX puts it. Another missing
  mesh or bone (`weapon_r` for the right hand too) logs an error once per class; the points on it stay at FFX's. A
  stand-in without the component has only the points it authors. A Blueprint that changes any point saves them all, so
  a later change to these defaults doesn't reach it.
  A weapon hand moved off `weapon_r` (an offset here, or an authored socket on the bone) is kept, rigid on the bone: FFX's
  hold turns the weapon about `weapon_r`.
  A point on the bone keeps that bone's axes, so an actor FFX attaches there follows the replacement's bone but turns
  with Epic's bone frame unless the Blueprint authors that point; the weapon hand and the right hand have the grip's.
  Harness 2026-12-05, bsil05 with BP_TidusRosaTest and the party tests (before the fits above): the points sat
  5-25 cm from FFX's (different bodies), Battle Effect Centre 7 cm on two and 32 cm on Tidus (FFX puts his on the chest).

#### Held weapons

FFX holds a weapon at a joint of the holder at a fixed offset (owner +0x1A0, +0x1A4): the hand joint + 8 (Kimahri + 9),
offset 0 for every party weapon. Its clips move that joint in the hand (at rest it points the weapon down the forearm;
Tidus's battle idle tilts the sword up to 12° either way, Yuna's not at all). Placement seats the weapon by sockets, as
above; the holder poses its hands:

- Playing FFX's clips, the FFX Pose node sets `weapon_r` itself, right after the retarget (`FFFXWeaponBoneWriter`, `FFFXRightHandHold`), on any
  mesh with that bone right under `hand_r`. It puts it where FFX's clip has the joint of the model's point 5
  (point 14's too for all the party but Rikku), from the same interpolated, crossfaded pose the holder shows, whether or
  not anything is held: FFX's clips place what a hand holds, not the item. Tidus's standing, walking and running clips keep
  the joint 6.3 cm out of his palm, his sword clips 1.8 cm, so a sphere centred on the point rests against the palm with no
  offset of its own. Rikku's `weapon_r` stays at rest: FFX hangs her claws off the shoulder, while a stand-in's
  default weapon point is on `weapon_r`, so her claws sit wrong until her stand-in authors `FFX_WeaponHand` on the arm.
  FFX turns the claws with the arm: after the clip, FUN_00838c90 copies the rotations of the holder's joints 9 to 11 onto
  joints 1 to 3 of models 0x403D to 0x4041 (w061 to w065), and `FFXWornClaws` does the same for a realized pair.
- `FFFXAnimNode_WeaponGrip` (FFX Weapon Grip) in the holder's Animation Blueprint, after FFX Pose, with no wiring, reaches
  the left hand to the weapon. Before each anim update, on the game thread, its `FFFXHandsOnWeapon` finds the weapon
  itself: the FFX actor FFX attaches to its character's weapon hand (`UFFXActor::GetHeldActors`), and that weapon's
  stand-in attached on this mesh's `weapon_r`. A weapon attached to the character but not on a `weapon_r` right under
  `hand_r` logs `[weapon-grip]` once per cause and the left hand leaves it be. It works on Epic's standard skeleton only
  (MetaHumans, the UE5 mannequins; names in `FFXGripBones`), and logs once on a skeleton without those bones. Both nodes
  read FFX's arms in the FFX Pose node's Source Skeleton, so that node must use the humanoid profile, whose `ffx_` arm
  joints they look up; on another profile they log an error and leave the hands be.

The hold follows the FFX Pose node's retargeter, which can't place `weapon_r` itself: its closest
mode, Orient and Scale, corrects a bone's direction from its parent by one world-space turn taken in the retarget pose,
which holds only while the hand faces as posed there (about 3 cm off on Tidus, estimated). The standard grip (`FFXGripStandard`, a weapon lying in the hand as
Tidus's sword does in the grip placed on BP_Tidus, its shaft along Z) on the mesh's palm is where `weapon_r` rests (Rosa's was added
there with Unreal's skeleton modifier); on FFX it is the spot on FFX's
palm that the retargeter carries onto it. The retargeter's FK arm chains copy each hand's turn away from its retarget
pose, so FFX's palm and the mesh's keep one fixed turn in every frame (12.7-17.5 degrees for the party, within about 1
degree, mostly from where the two skeletons put their knuckles: the hands' skin differs by about 2 on average);
`FFFXPalmFit` reads it off the retargeter's source and target retarget poses. For the four fist holders the
spot is instead where FFX's weapon origin rests on FFX's palm (`FFFXPartyHold::GripOnFfxPalm`): measured from the dump,
every in-hand frame keeps it there to a hundredth of a palm except slides and throws, so the weapon's origin lands on
the grip. `weapon_r` goes off its rest as FFX's joint sits off that spot: for a fist its slide along the shaft is
sized from FFX's arm (`ffx_upperarm` to `ffx_hand`, the retargeter's Arm chain) to the mesh's, and its distance
across the shaft, or any distance for the others, from FFX's palm to the mesh's within one palm of the grip (so the shaft sits in the mesh's fist as in
FFX's; Kimahri's hands are 2.4 times Rosa's against 1.3 times for his arms) and by arm beyond. It turns exactly as FFX's
and carries FFX's rocks, Auron's spins, Kimahri's slides along the lance and Tidus's victory twirl. An NPC's mitten hand has one finger joint, which gives its palm a length but no sideways direction, so its hand joint's
own turn stands in for the knuckles', in the retarget pose and in every frame: the chains keep that turn fixed to the
mesh's palm just the same. Its spot is where the held joint rests in its own bind pose, so `weapon_r` moves off its rest
only as clips move that joint, and it turns by the joint's own axes. The weapon arm stays as
the retargeter puts it: on its hand the weapon lands within a few centimetres and a degree of FFX's at the mesh's size.
Then:

- Rikku's worn claws are skipped; they follow the bone their stand-in wears them on;
- the left arm reaches the weapon by two-bone IK while FFX's left hand is on it (`FFFXPalmFit` on FFX's left palm,
  turned by the left hands' retargeter turn, its place along the shaft sized by arm length, or the weapon's
  `FFX_OffHandGrip`). Off a socket it first slides along the shaft to the point nearest the retargeted hand that is no
  farther from the shoulder than that hand, so the elbow keeps at least the retargeter's (FFX's) bend: a two-bone arm's
  bend follows from its reach alone. That point moves only as the hand does, so it never jumps between two spots on the
  shaft; the side of the weapon hand it stays on still switches as FFX's knuckles cross that hand's grip.
  The slide stays on the weapon, half a palm in from its ends, and a palm clear of the weapon hand's grip on its own side
  of it (Kimahri's left elbow went from 32° against FFX's 59° to 58° against 58°). Out of reach it slides to the nearest
  spot in reach. Past 90% of the arm's length the reach eases
  toward full extension (soft IK), as a plain two-bone solve snaps a nearly straight arm fully straight for a few
  centimetres more. The elbow bends to the side the animation bends it, swung with the arm onto the target, since on a
  nearly straight arm the animated elbow's side of the new shoulder-to-hand line flips with the slightest move. The hand
  eases on as FFX's knuckles come from 30 cm to 5 cm of the weapon, never faster than a full fade in an eighth of a
  second, its target moving straight from the animated hand to the weapon and the arm solved fully at every step.

`FFXPartyHolds` covers the cutscene close-up models too: c101 to c107 share c001 to c007's hands and weapon joints, but
for Wakka's, a quarter turn off. Their fists close on the same spot (Tidus's and Auron's measured over their cutscene
clips; taking a real little finger for the palm's side shifts it about 0.7 cm along Tidus's handle). It keeps each party member's hold style and the axes FFX builds that member's weapon models on (every model
of one member shares them), so nothing waits on a clip bank. A stand-in weapon's origin goes where FFX's weapon
has its own, with the standard's axes: the middle of a sword's or staff's grip, the centre of Wakka's ball, the
middle of Lulu's doll. A realized weapon (`AFFXRealizedWeapon`) keeps FFX's origin and turns its mesh to those axes.

#### Hands on other characters

`FFFXAnimNode_HandsOnHumanoid` (FFX Hands On Humanoid IK), after FFX Pose and before FFX Weapon Grip, lands the hands on
the bodies FFX's hands touch. It is a nudge of 10 cm at most (`FFFXTouchTarget::MaxNudge`), for stand-ins of about their
FFX character's height and arm proportions; a body built otherwise needs its own motion. Before each anim update, on the
game thread, its `FFFXHandsOnBodies` works out where the palms go:

- It only looks while a field script holds the player and the actor plays a room's motion (an `_roomNN_` bank), never in
  battle, and steps aside while a mod's own animation plays instead. The mod reads the first from the field's script
  controller (`0x1325BA3` bit `0x10`, set by `FUN_00871f30` while the player lacks control or a message is open) and sends
  it on `ffx.player` (`UFFXPlayerSubsystem::IsHeldByScript`).
- FFX's palm is measured off 14 limb segments of each body near it. It touches a limb within that limb's own distance
  (8 cm for a hand, 18 for the spine) if it faces it, and the touch fades over the 10 cm past that.
- The mesh's palm goes as far off the same limbs of that character's stand-in, then out of the stand-in's physics asset's
  shapes, fingertips too. A body FFX draws itself has no stand-in to measure, so the palm goes where FFX's is.
- Two hands on each other each go half the way.

On the anim worker the node turns that into an offset of the hand that changes at 60 cm and 120 degrees a second at most.

#### Hands on held items

`FFFXAnimNode_HandsOnItem` (FFX Hands On Item IK), after FFX Pose (and FFX Hands On Humanoid IK) and before FFX Weapon
Grip, reaches the right arm so `weapon_r` lands on FFX's point 5 (Right Hand) while an item FFX attaches there and UE5 doesn't
replace hangs on it: the trials spheres, NPCs' tools. A stand-in's hand isn't where its FFX character's is, so without it the item floats off
the hand: about 8 cm for a sphere in Rosa-sized Tidus's hand, about 20 for stock Rosa holding Kilika's port workers' hammer and
saw. Before each anim update, on the game thread, its `FFFXHandsOnItem` looks for a drawn actor attached at point 5 whose
model nothing replaces: a stand-in, or FFX's own model lit by UE5, attaches to the hand itself. FFX's point 5 is read off that item, whose origin FFX puts on the
point each tick: the mod sends each actor's place, not a body's joints. Point 14 (Weapon Hand) is left alone: party weapons hang there and are
always shown in UE5 with their owner, so they are FFX Weapon Grip's, and a two-handed or armored arm there would need the
off hand and wrist too. The left hand isn't covered.

On the anim worker the wrist moves by the gap between `weapon_r` and FFX's point 5, keeping its own rotation, eased in and out
over a sixth of a second, held short of full reach like FFX Weapon Grip's, and scaled by FFX's share of the pose
(`FFXMotionReplaced`). FFX's point 5 moves at 30 Hz, as the item does, so the hand steps with it.

#### Worn armor

FFX shows the equipped armor as a model of its own (its chr/wep models w066-w098, five or four per party member,
`FFXWeaponOwners`), hung like a weapon but on point 15. A character actor keeps two slots: the weapon at `+0xAF4` and
the armor at `+0xAF8`, their model ids at `+0xB04`/`+0xB06`, attach points at `+0xAFC`/`+0xB00`, each loaded only
while its bit of `+0xB14` is set (`FUN_00861850`, re-equipped by `FUN_008CFD70`). The armor's model is the equipped
armor's `model_id` (`FUN_007ABB70`: the member's equipped armor index at `0x0113208A + member * 0x94`, its equipment
record `+0x0C`). Point 15 is the left forearm joint plus a fixed offset (Kimahri: `l_arm` under it), so the armor
never moves on the forearm; Lulu's is her left hand's `l_weapon`, bent off the forearm by the wrist. Kimahri's and
Rikku's have chain bones FFX's cloth swings.

The armor standard (`FFXPartyArmor`): X along the forearm to the wrist, Z the way the upper arm leaves the elbow,
Y = Z ^ X. Measured over every battle clip, point 15's joint keeps one square turn of it in every frame for all but
Lulu (17 degrees at the median); a MetaHuman's `lowerarm_l` keeps it too, a quarter turn about X (Y = its +Z, Z = its
-Y), so `armor_l` is authored with those axes where the armor should sit. Along the forearm FFX puts it, in forearm
lengths from the elbow, then off the axis along +Y: Tidus 0.65 and 0.32, Yuna 1.1 (past the wrist) and 0.18, Auron
0.6 and 0, Kimahri 0.79 and 0.3, Wakka 0.36 and 0, Lulu 1.23 and 0.38 (on the hand), Rikku 0.7 and 0.18. A realized armor keeps FFX's origin and size
and turns its mesh to the standard, so the bone's place decides whether it floats: the party test bodies put `armor_l`
0.65 forearm lengths from the elbow and 0.5 cm outside the outermost surface along +Y (skin, or a sleeve over it),
measured once from the body's and outfit's meshes in their rest pose. FFX's off-axis distance is not reused: it is sized
to FFX's thicker arms.

Only Auron's and Wakka's armor wraps the forearm (a ring seen down the arm); the other five sit on its outside (plates,
Kimahri's bracer, Rikku's disc). So a replaced party member gets the five realized, but Auron's and Wakka's are only
hidden (`EOwnedLook::Hidden`): a cuff sized to FFX's arm fits no other body. A stand-in that ships fitted ones claims
those models itself.

### Skeleton profiles

`UFFXSkeletonProfile` (C++ subclass, run on its CDO) turns an `FFFXModelSkeleton` into an
`FFFXSourceSkeleton` once per model: per bone a name, parent, rest and the joint it follows, optionally
positioned on one joint and turned as another (fused bones); `bHalfTurn` turns it half as far as its joint; a bone
following no joint holds its parent's pose (pads). `FFFXSourceSkeleton::Build` validates the result (one root,
parents first, unique names, joints in range) and stands the rest on the floor: NPC rigs put the hips at the origin
with the legs through the
floor and their clips lift the root, which floated retargeted targets. A root at the feet (Lulu's) goes on the floor
itself, whatever hangs below it. Shipped: **FFX** (every joint as
`SkeletonNode_N`, any model), **Humanoid**, **Doll** (Lulu's dolls w051-053/056 under humanoid names; fails
on w054/w055).

### Humanoid labelling

All humanoids share one core, but joint numbering and branch order differ, so labels come from structure.
FFX was rigged in Softimage: chains are root → bones → effector, the next root under the effector. No file
keeps the roles, but CHRDATA rest does: a chain's first bone has rest translation 0, later bones lie along
their parent's x, an effector has zero rotation at (length, 0, 0). NPC rigs are chains throughout, the HD
party rigs only in places.

`FFFXHumanoidLabels` tries `FFXChainHumanoidLabeller`, then `FFXJointHumanoidLabeller` (the joint walk,
for Lulu c006/c106/c906 and HD Kimahri c104/c904). Prototype measurement on the 2026-10-22 dump: 222/224
NPCs, 32/32 party; where both label, every label agrees. n250 (one-bone arms) and n297 (unskinned head)
fail.

- Pelvis = deepest joint above every weighted joint; its upper limb reaches highest (Y-down).
- Spine up to the split three limbs leave; neck = the limb reaching highest; head = last weighted joint
  before hair or a collar splits off, or a lone childless bone (a jaw) hangs off it. A close-up's face frame,
  fixed to the head pivot by an axis swap, is dropped: the pivot is `ffx_head`. The neck's first and last
  joints are `ffx_neck_01` and `ffx_neck_02`.
- Arms = clavicle, upper, fore, hand chains; the hand continues the arm's direction (props branch at an
  angle). Robed NPC arms end at the forearm.
- NPC hands end in one tip chain (`ffx_mitten_*`, the whole hand's curl). Party fingers: of three roots
  the thumb is the most forward (-z); of five, the root farthest from its nearest neighbour. A finger is
  labelled at its first joint (`_01`) and its last (`_02`), a third between them `_mid`.
- Legs = two-bone chains a foot chain or tip hangs from (skirts and coat panels are leaf chains).
- Left is +x for a body facing -z; every real foot points -z, and the toe is checked.

The Humanoid profile's canonical skeleton: labelled joints plus every unlabelled skinned joint under its
FFX name (Tidus's forearm-twist helpers turn 32-58° in his clips). Pads fill what a rig lacks (`ffx_neck_01`
and `ffx_neck_02` above the head, the Neck chain ending at `ffx_neck_02`; robed hands, finger segments, toes).

- **Spine fillers** (`FFXHumanoidSpineFillers`) keep the Spine chain one-to-one with the MetaHuman's. FFX first bends
  14-18 cm above the hips and the MetaHuman's spine_01 sits at 5, so `ffx_spine_hips` holds the pelvis's pose,
  `ffx_spine_half` turns half as far as `ffx_spine_01`, and spine_03 up turn as FFX does. The rig's Spine chain starts
  at `ffx_spine_hips`; started at `ffx_spine_01` it folds leaning bodies at the hips.
- **Thumb base**: FFX's thumb has no joint inside the palm, where the MetaHuman's thumb_01 carries palm skin. The rig's
  thumb is `ffx_thumb_01`, a pad still on the hand, then `ffx_thumb_mid` and `ffx_thumb_02`, which follow FFX's first and
  last thumb joints (`ffx_thumb_joint_*`). The retargeter's thumb chains must be One to One, or thumb_02 gets half a turn.
- **Pelvis fuse**: FFX's pelvis (SkeletonNode_1) only translates; the body's turn is on a hips joint
  (c001 SN75) at the same spot. `ffx_pelvis` sits on the leg split, follows the pelvis and turns with the
  hips, because the MetaHuman pelvis parents spine and thighs. FFX pelvises sit 14-18 cm above the leg
  split, which made a proportion-matched MetaHuman cover ~0.86 of the hip travel.
- **Hand roll**: every party member binds the index straight forward of the middle except Wakka (90° off,
  his clips roll it back), so the profile rolls each fingered hand's rest until index-from-middle points
  forward.
- **Mitten fingers** start at the knuckle line: `ffx_index_01`/`ffx_middle_01` follow the mitten at the
  hand's end, `_02` its effector, resting straight with only the mitten's twist.
- **Ring and pinky** on a hand without them (party hands, NPC mittens) copy the middle finger's bones, so every
  hand fits the rig's five finger chains.
- **Pose taste is not the profile's job** (settled): joint lines are not the visible pose, and
  straightening NPC elbows and wrists by them bent the MetaHuman's wrists. A Reference Model's stance does aim the
  arms, but a mitten hand turns with its forearm, so its wrist keeps its own bend. Hand flare and mitten curl belong
  in a per-family retargeter (`IK_FFX_NPC_Retargeter`).

One IK rig on the canonical names (`/Game/FFX/Retargeting/IK_FFX_Humanoid`, hand-edited) serves every
humanoid: the source side only resolves chain start and end bones (`FRetargeterBoneChains::Initialize`).

## Editor

### FFX source library

Editor only (`Private/CharacterSource/`). After the asset registry's initial scan, and two seconds after the
extract folder last changed, it generates in memory under `/Game/FFXSource/<kind>/<model>/`, per mounted
model:

- `SKM_<model>` + `SK_<model>`: the profile's skeleton wearing FFX's mesh, untextured. Vertex blocks are
  recognised by shape (five layouts across the dump: position and normal first, weights then skin-bone slots
  last). Each FFX joint's weights move to the bone that carries it (`FFFXSourcePoseMapper::GetBoneByFfxJoint`).
  FFX's index order is already UE's front-facing winding.
- Every dumped clip it or a related model owns, as `<Bank>/AS_<model>_<motion>`, keyed one per FFX frame
  plus a looping copy of frame 0. Names come from `motion/motion_names.tsv`; others are `AS_<model>_clip<i>`.
  Clips are rebuilt only when a dump file's CRC changes.

Nothing is saved: `/Game/FFXSource` is on AssetTools' writable-folder deny list and every package stays
clean; commandlets skip generation. The deny list hides a mesh's **Create** submenu, so right-click a source
mesh > **Create IK Rig...** (`FFXSourceMeshActions`) makes a rig outside the library with the profile's
retarget chains (`UFFXSkeletonProfile::GetRigChains`).

**Mounting**: Editor Preferences > Plugins > FFX Bridge > Library Mounts (per user, empty by default), edited
from the **FFX Actors** tab (`SFFXSourceCatalog`): every dumped model by kind, a mount checkbox with a profile
picker (default from `FFXSourceDefaultProfile`'s manual table), and an actor-replacement checkbox with a
Blueprint checklist (`FFXReplacedByMenu`). Unchecking keeps the entry, disabled.

**One skeleton per model** (`FFFXModelSkeleton`, read by `FFFXSkeletonFile`): its joints are the CHRDATA bones,
every bone the clips drive (c001: 136, its mesh carries 79). Each joint has `RestLocal` (CHRDATA rest,
`FFXBoneLocal`) and `BindLocal` (the skinned mesh's bind where one carries it, else rest; m009's differ by up
to 11 units). A rigid mesh rides the bone of the last part placing it, 100% weighted, so props and weapons
play clips like skinned meshes. Editor and runtime parse the same FXSK. Refused: m130 (a second mesh skinned
to `SkeletonNode2_N`), c999 (mesh and CHRDATA parents disagree), s031 (meshes no part places).

**IK rigs on source meshes** (`FFXSourceRigs`): a rig saves its preview mesh's names, parents, poses and a hard
pointer, none editor-only, so a rig on a library mesh would ship FFX's bind pose. Before saving, a rig previewing
`/Game/FFXSource` gets identity poses and no pointer; the copy is refilled on load, after saving and after each
library refresh. Writes go straight to the copy, because `UIKRigController::SetSkeletalMesh` `check()`s solver
and goal bones against it. Retargeting never reads a source rig's copy.

### Dump

The **Dump FFX** toolbar button asks the running game over `FFX_UE5_DevDump` (layout 1, `FFXSourceDumpClient` ↔
`DevDumpChannel`):

- Every motion bank on disk into `motion/` with `motion_names.tsv`: each model's own banks, every room's event groups
  (`m<owner>_room<r>_emg<n>`) and the resident `regmot` (`m<owner>_regmot`).
- Every model's cluster loaded with the vertex capture armed (`ModelSkeletonDump`, one model per update) into
  `skeletons/chr_<kind>_<model>.fxsk` (FXSK v10: model id, CHRDATA from disk with its point table, meshes with each segment's
  `m_modeIndex`; skinned meshes first).
- `loadPCluster` returns null for a cluster FFX already holds, so its geometry is read back from the GPU
  (`GpuBufferReadback`): the game thread AddRefs the buffers, and the copies run inside FFX's next
  `DrawIndexed`, where FFX already owns the immediate context.
- Each half writes `<folder>.partial/`, then replaces the folder.
