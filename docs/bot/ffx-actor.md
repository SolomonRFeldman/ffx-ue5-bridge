# Actor

Notes on `actor.cs` that don't fit as inline comments.

## `chr_id` matches the `PcModelId`/`*ModelElementId` numbering (verified 2026-07-31)

Confirmed live: for Tidus, `Actor.chr_id == 1`, matching `PcModelId.chr_tidu == 0x1` (`ids/PcModelId.cs`),
which is also the `c001` code embedded in the asset path `chr/pc/c001/mdl/d3d11/c001.dae.phyre`.

So `chr_id` isn't a scene-local slot index — it's the same ID space as the model element ID
constants. This means any `Actor*` can be correlated with its loaded mesh asset path by reading
`chr_id`, looking up the matching `*ModelElementId` constant (`PcModelId` for party members;
presumably `NpcModelElementId`/`MonsterModelElementId`/`SummonModelElementId` for other actor
kinds, unverified), and matching that code against `FhApi.Clusters.snapshot()`'s resident paths.

## `chr_optpos_vec_0..25` (offsets 0x524-0x6C4)

**Confirmed live per-frame world-space limb/joint tracking (2026-08-02).** Logged all 26 vectors for
c001 every 15 frames while standing still and while walking (`DataSyncModule.log_optpos_probe`,
`fahrenheit/logs/20260802_022634/FfxUe5.DataSyncModule.log`):

- `optpos[0]` == `chr_pos_vec` exactly, every sample — it's the root/pelvis point.
- The other 25 are independent world-space points (`w=1.0`, same coordinate frame as `chr_pos_vec` —
  no local-to-world transform needed). While standing still they still drift slightly frame to frame
  (idle sway/breathing), and while walking they translate together but each with a different
  delta/phase, matching a walking gait rather than a rigid group move.
- `optpos[11]`, `[12]`, `[21]` are always `(0,0,0,0)` — unused/inactive slots.
- Several indices are always identical to each other: `[6]==[10]`, `[3]==[16]==[17]`, `[5]==[14]` —
  likely duplicate references to the same physical point (e.g. a hand and its default
  weapon-attach point when unarmed).

This is a sparse set (~20 unique live points, not a full skeleton — `PMesh.m_skeletonMatrices` has
53 bones, `m_defaultPose` has 79) but it's directly on the live per-actor `Actor` struct, in world
space, and needs no clone-pointer hunting. Good candidate for driving limb-accurate placement
(including a live ground/foot reference instead of a static per-model offset) without full skinned
animation streaming.

Not yet identified: which index is which body part (head/hands/feet/weapon tip/etc). Next step
would be triggering specific animations (weapon draw, attack, item pickup) and watching which
index moves distinctively to label them.

## `chr_resource_handle` (offset 0x1C4, not yet in `actor.cs`)

**Confirmed live (2026-08-02).** `Ch_Allocate` (`FUN_00825010`, the function that spawns every
`Actor`) stores the result of loading the character's legacy `.chr` file here, as the very first
step of allocating the `Actor`. See `ffx-chr-format.md` for the full `.chr` format writeup and the loader
call chain - this is the field that connects `Actor` to it.

## Skeleton, bind pose, and animation fields (not yet in `actor.cs`)

**Confirmed live (2026-08-02)**, traced from `Actor+0x1C4` via static decompilation (no debugger -
see `ffx-chr-format.md`'s "Skeleton binding", "Bind pose", and "Animation clips" sections for the full
writeup, including the `Ch_GetRestPoseMatrices`/`Ch_MotionSetupFcurve`/`Ch_SetMotionSeq`
functions these come from):

```
[FieldOffset(0x1C0)] public void*  skeleton_descriptor;       // bone count at +6, type code at +4/+8, bone array at +0x10
[FieldOffset(0x1BC)] public void** bone_descriptor_pointers;  // array[boneCount], stride 0x38 - per-bone descriptors
[FieldOffset(0x328)] public void*  rest_pose_table;            // 0x160-byte-stride per-bone bind-pose records (Ch_GetRestPoseMatrices' source)
[FieldOffset(0x718)] public int    motion_start_frame;
[FieldOffset(0x740)] public int    motion_current_frame;       // what Ch_MotionGetFrame returns
[FieldOffset(0x748)] public void*  motion_channel_pool;         // per-DOF-channel runtime state, stride 0x2C, boneCount*9 entries
[FieldOffset(0x74C)] public void*  motion_active_fcurve_list;   // linked list of channels needing per-frame keyframe evaluation
```

Not yet added to `actor.cs` itself - documented here and in `ffx-chr-format.md` first since the per-frame
pose-evaluation function (whatever advances `motion_current_frame` and walks
`motion_active_fcurve_list`) hasn't been found yet, so the exact meaning of `motion_channel_pool`'s
per-entry output value isn't confirmed beyond "an IEEE float at the struct's `+0x1C`
for constant/fixed channels".
