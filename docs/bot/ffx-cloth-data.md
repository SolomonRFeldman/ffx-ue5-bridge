# FFX cloth data

What FFX stores for a model's cloth, and how its solver uses it. Decoded statically, 2026-12-18 (Ghidra on FFX.exe,
the PS2 `.chr` files and the HD `.cdf` files). What was also checked live
says so.

## Where it lives

All offsets are relative to CHRDATA section 0 (the skeleton header). Its pointers are relative to the header's +0x00.

| What | Where |
|---|---|
| Part record | header +0x10 array, stride 0x28 (version 0x1521) |
| PS2 vertex rest positions of a part | part record +0x04 u16 count, +0x08 s16 x,y,z (stride 6) |
| Cloth patches of a part | part record +0x18 u16 count, +0x1C array, stride 0x24 |
| Model colliders | header +0x2C u32 count, +0x30 array, stride 0x40 |
| Cloth triangles | the HD `.cdf` beside the model |

### Patch (stride 0x24)

| Offset | Type | Meaning |
|---|---|---|
| +0x00 | s16 | pinned particle count (the list's first N) |
| +0x02 | s16 | free particle count |
| +0x04 | f32 | gravity: added to every free particle's Y (FFX down) each step, twice, times actor scale |
| +0x08 | ptr | particle list: s16 PS2 vertex indices of the part, pinned first |
| +0x0C | ptr | constraint list (below) |
| +0x12 | s8 | collider count |
| +0x13 | s8 | bone point count |
| +0x14 | ptr | collider list: s16 indices into the model's colliders |
| +0x18 | f32 | velocity retention: next step's velocity = (position - previous) x this |
| +0x1C | s16 | total particles (pinned + free) |
| +0x1E | s16 | tail: the last N particles skip colliders |
| +0x20 | ptr | bone points, stride 0x20: f32 x,y,z (+pad) offset, s16 bone at +0x10 |

Seen values: retention 0.1 to 0.8 (Shiva 0.2 / 0.388 / 0.8, Kimahri 0.1 to 0.8), gravity 50 to 400.

### Constraints

Blocks of {s16 type, s16 count, 8 bytes}, then count x {s16 a, s16 b, f32 length, f32 length squared}; type 0 ends
the list. Indices count the patch's particles; indices at or past `total` name its bone points.

| Type | Rule | Moves | Typical use (c004, s004) |
|---|---|---|---|
| 1 | at most length | b | edges that only pull; pin-to-free leashes; leashes to bone points |
| 2 | at most length | both | free-free edges |
| 3 | at least length | b | keeps free particles away from pins (the body) |
| 4 | at least length | both | (none seen) |
| 5 | exactly length | b | sticks off pins and between free particles |
| 6 | exactly length | both | free-free sticks |

### Bone points

Extra kinematic particles placed by other bones (offset in the bone's frame), appended after the patch's particles.
Type 1 constraints leash cloth to them: Kimahri's loincloth (patch 10) has 38 leashes to his thighs (bones 78, 79),
Tidus's part 1 patches hang off bones 60/61.

### Colliders (stride 0x40)

| Offset | Type | Meaning |
|---|---|---|
| +0x00 | f32 | radius r |
| +0x04 | f32 | r squared |
| +0x08 | s16 | shape: 0 sphere, 1 plane, 2 ellipsoid |
| +0x0A | s16 | bone |
| +0x0C | f32 | ellipsoid axis factor k (others store r/2000, unused) |
| +0x10 | f32 x,y,z,w | centre (sphere, ellipsoid) or a point on the plane, in the bone's frame |
| +0x20 | f32 x,y,z,w | plane normal or ellipsoid axis, in the bone's frame |

- Sphere: a particle inside r x s is pushed to the surface; s is 1.03 for nearly every model (FUN_00824b40).
- Plane: a particle behind it is pushed out by 1.2 times its depth.
- Ellipsoid: radius r across the axis and r / k along it (Shiva k 0.43: a long capsule; w001 k 8: a disc).
- Seen: Yuna 19, Auron 12, Shiva 7, Kimahri 6, w001 1, w016 and w023 none. A weapon's colliders sit on its own
  bones, so FFX never collides weapon cloth with the wielder.
- Shiva's collider 6 is a sphere of r 12500 on bone 0, centred 12350 below: a floor.

### `.cdf` (HD, FUN_00826340)

6 f32 bounds, then records until a u16 0xFFFF: {u16 part, u16 patch code, s16 triangle count, pad}, then 32 bytes
per triangle: 3 u16 PS2 vertex indices, u16 tag, 24 bytes FFX doesn't read here. FFX keeps them on the actor, in order: runtime
part (+0x1BC, stride 0x38) +0x2C lists its patches; a patch's +0x40 s16 count, +0x44 corners, +0x48 tags. A patch's triangles use exactly
its particles (checked for every patch of s004 and c004 whose code has one tag). Tags are patch + 100 x sub-group;
code % 100 is the patch.

## How the HD mesh follows the particles

FUN_00827e90 binds each HD cloth vertex once (or loads the binding baked with the model): its paint stream (16 bytes
per vertex, x/y/z compared with 0.3) says whether the vertex is cloth. A cloth vertex binds to the nearest triangle
of its segment's patch (FUN_00828c10, segment +0x40 part, +0x42 patch code), as barycentric weights. Only triangles whose
tag suits the code count (FUN_00829870): code / 100, when not 0, names the tag's sub-group, with exceptions for c002, c003,
c004, c007, c029, c067 and c068. So the halves of Auron's split coat tails (codes 100 and 200 of one patch), whose edges
touch at rest, each follow their own side. "Nearest" is by the triangle's plane, within widening bounds on the weights.

The result stays in memory: the model's loaded-file record (FUN_00840850, +0x20) -> +4 meshes -> +4 segments -> +8, 8 bytes
a vertex {u16 flags, u16 triangle or 0xFFFF, f32 height}, +0xC the weights. Flag 1 keeps the vertex 1.1 times its height off
the triangle; without it FFX lays the vertex flat on it. Each frame
FUN_0082dbc0 rewrites the vertex from its triangle's three particles. HD positions x 1000 are PS2 units.

So FFX's PS2 particles are a coarse simulation mesh and the HD mesh is skinned to it: the same split as Chaos Cloth's
sim mesh plus render-mesh mapping.

## The skin pass before the solver (FUN_00832110)

The job (FUN_0082e390) runs FUN_00832110 on an actor, then the solver, then the HD rewrite. The pass poses the PS2
vertices of each part with cloth by their bones, into the part's vertex buffer (runtime part +0x08, floats, part bone's
frame): sum of weight x (part bone^-1 x bone) x vertex. So pins follow their own bones, not the part's. Skins are 0x0C
records at skeleton header +0x14, count at +0x08: {u16 bone, u16 part, u16 part bone, u16 kind, ptr data}. Data opens
with {u16 count, u16}, count x {s16 x, y, z, u16 vertex} placed whole, then:

- kind 0 (FUN_006ee570): runs of {u16 count, u16 page}, count x {s16 x, y, z, u8 weight / 255, u8 vertex low byte},
  ended by a count of 0xFFFF and two bytes; one list of runs that set the vertex, then one that add to it.
- kind 1 (FUN_006ed9e0): {u16 count, count x {s16 x, y, z, u16 vertex, u16 weight / 10000}}, one that sets, one that adds.

Vertices no skin names keep what they hold. So while the solver doesn't run, skinned cloth goes back to its skinned
pose and unskinned cloth (a weapon's ribbon) stays where it stopped.

## The solver (FUN_00822de0)

Verlet in the part bone's frame, one pass per frame (more after a warp). Per free particle per frame: velocity x
retention, plus gravity, wind (rand() % 1000 x strength x actor scale, one push per patch, along FFX's global wind
direction or the actor's override at +0x804), plus the part's world motion as inertia (actor +0x814 vertical,
+0x818 horizontal). Then the constraint list in order, then colliders (skipping the tail), then an optional ground
plane at the actor's feet (actor +0x820 & 8). Pinned particles are copied from the part's vertex buffer, which
the skin pass below has just posed, bone points from their bones. Per-model special cases (FUN_00824a60, FUN_00824b40, FUN_008316d0) single out a few patches of
actors 2, 3, 4, 6, 7, 0x66, 0x67, 0x68, 0x6b.

The solver runs only while the actor's flags (+0x194) hold both 0x200000 and 0x400000; otherwise it writes nothing
(see the skin pass for what shows then). Beyond the flags, it skips every actor but Tidus (1, 0x4001) in
rooms 0x15D (znkd06, the intro) and 0x84 while FUN_00787360() <= 1 and the wind is over 399, so the intro's planted
weapons fly a while and then freeze where they are. FUN_00824a60, a check with no side effects, runs once per patch
only when the solver does: the mod hooks it to tell UE5 whose cloth FFX ran (ActorClothRuns). Every push is world
space, turned into the part bone's frame (by the inverse of its world matrix) before it's added, so gravity is the
world's down whichever way the part faces. Gravity and the pushes land as a displacement per frame, at 30 a second.
When the part moves too far in a frame, or the actor asks (+0x810, +0x820 & 4), the patch restarts: its push and speed are
dropped, one pass drops every free particle 100 model units, then +0x812 extra passes settle it. Too far is 3.4 model units
on an actor who moved in that frame, 0.3 on one who moved 0.1 or less, both halved in the frame a motion starts (+0x820 & 2),
and 17 in battle (FUN_00780c90: Btl state, or a battle queued). In battle the trail along the ground is also at most
+0x81C times the part's move (FUN_00824920: 2 for actors 2, 3, 0x2D, 0x66, 0x67; 0, no limit, for the rest), and the part's
whole rise and fall counts, not just what it moves against the actor.

The ground plane (+0x820 & 8) is set as a motion starts (FUN_00824800): actors 2 and 0x66 in motions 0x2113D to 0x2113F,
0x6610CC and all of room 0xA1, actors 7 and 0x6B in rooms 0xB7 and 0x135. Its points stop there too if they skip colliders.

A sphere pushes a particle out to radius x f, f from FUN_00824b40 (1.03 for nearly every model). An ellipsoid (shape
2) measures (k x along its axis)^2 + across^2 against (f x radius)^2, so it reaches radius / k along the axis.
A plane pushes back by depth x 1.2.

## What gives FFX's cloth its looseness

Simulated offline from the rest pose, 2026-12-18 (FFX's steps against a converged solver, the part then turned 40 degrees):

- Gravity 200 moves a free particle 4 cm a frame, 3600 cm/s^2: 3.67 times the world's. The retentions are set against it,
  so with the world's gravity the same damping makes cloth take 2 to 10 times as long to move.
- The links contradict each other, and one ordered pass a frame leaves them that way. Solved until they all hold, they
  lock: Kimahri's patch 6 moves 0.4 cm for FFX's 6.0, his patch 9 0.1 for 3.7, Tidus's shirt 0.2 to 0.7 for 1.1 to 2.0.
- The same holds for time: one pass each 30th of a second, FFX's own frame, is FFX's cloth. Chaos's step at that rate, with
  odd links pulling only B, matches FFX's solver to 0.00 cm on all 355 patches of the 113 cloth models, tipped,
  run and settled. Two passes a 60th of a second apart rest 0.9 cm away and run 1.5 cm away, up to 19, and set the
  Brotherhood's flag spinning; letting A give way and tethering points to their pins hid part of that, and at FFX's rate
  both only do harm.
- Checked against FFX itself: Auron's coat traced from memory through a bsil05 attack (each particle, each tick) is 0.0 to 0.5
  cm from FFX's solver rerun offline on the traced joints, and was 1 to 16 cm from ours at 60 a second. That is parts 1 and 4;
  part 2 is the spare sleeve FFX hides, whose pins it leaves unposed, so it says nothing.
- A cloth point's turn is fitted to the points it shares a triangle with. Its links also lead to bone points on the body,
  which turned c102's earring inside out: 687 of 12275 triangles shaded backwards by links, 167 by triangles.
- A .cdf triangle may name a vertex its patch doesn't simulate (c102, c104, m248, n070, n071, n100, n102, n222). FFX draws
  with it where the skin poses it, so the mod sends it as a pinned particle.
- The Brotherhood's lens (shape 2, k 8) lies over its handle and guard. As a box it caught the flag and held it against
  the handle (7 to 9 degrees off straight down in the intro's wind, from three of six sides, for FFX's 29); as a
  lens that pushes a point out along the line from its centre, as FFX does, it lets the flag fly from every side.
- Chaos's scaled sphere never worked as that lens: PerParticlePBDCollisionConstraint.ispc masks a shape's type with 0x3F,
  which drops IsScaled, and reads the wrapper as a plain sphere. Read live in znkd06 (c102's earring, body points and
  collider centres within 0.01 cm of FFX's): FFX's points lie on the chest lens, ours were up to a fifth of the way in.
  FFXClothSolver's own FEllipsoid has a type ISPC doesn't know, so Chaos asks the shape itself.
- The last `tail` particles skip colliders: Chaos collides them with the rest, then they are put
  back each pass. Only c102's patches 0, 1, 10, 11, 14 and c045's 2.1 have any.
- FFX's wind shoves a whole patch alike. Chaos's lift lets the narrow streamer fly 42 degrees out for FFX's 32 at the
  stock 0.035; at FFX's 30 solves a second and lift
  0.015 the flag leans 24 to 28 for FFX's 29, the streamer 27 to 38.
- Gravity, wind and lengths scale together: FUN_00705db0 inverts the part's matrix by transposing it, which leaves the
  actor's scale squared in, and the solver's factor (actor +0x1C4 -> +0x3C) is one over that scale. So a patch's gravity is
  the same in the model's own units at any size, and in the world it grows with the actor (Shiva is a small model drawn 4 times
  its size). In Chaos's air that is wind times the scale and air density over it.

## What our solver takes from FFX

UE5 solves the cloth as FFX's tick advances, and in between shows it on the way from the last solve but one to the last, on
the bones as they are then. So what cloth does against the body shows one tick later than FFX's.

The mod reads each value from FFX as it publishes the model, so no table is copied.

- **Trailing.** FFX pushes a patch back as its part moves: each frame by the part's world move d, times (|d| / 1.7)^2,
  times the actor's horizontal factor (+0x818). Vertically it pushes by the part's move against the actor's, times +0x814,
  while +0x820 & 1 is set, as it was on every cloth actor read live (field and battle). An attached weapon's own position
  stays at zero, so all its rise and fall counts. FUN_00824f90 sets both factors from a table at 0xC495B0 {model, vertical,
  horizontal}: 1.0 and 0.5 by default; horizontal 0.2 Yuna, 0.15 Lulu (vertical 1.6), 0.3 Rikku, 0.05 to 0.2 for a few others.
  The mod says each frame whether FFX is in battle, which changes the limits (above). Past them UE5 only drops the push, so
  the cloth falls straight instead of jumping there as FFX's does.
- **Ground.** The mod says each frame whether the actor's cloth rests on the ground; UE5 takes it as flat, at the actor's feet.
- **Retention.** Each solve keeps its share of a point's speed, then adds gravity, air and the trail, as FFX does. Chaos's own
  damping moves a point by (1 - k) / -ln k of its speed, so it is off.
- **Planes** push a point out by 1.2 times its depth, as the ground does.
- **Collider size.** FUN_00824b40, called per patch, is 1.03 but for c007 part 0 patch 3 and c107 2.0, 2.1 (1.25), c006 3.0
  (1.05), c003 1.1, 2.1 and c103 1.0 (1.0), and a few rooms and motions; one that changes after the model is published isn't
  followed.
- **Binding.** A PMeshSegment names its cloth part (+0x20, u16) and patch code (+0x24, u16), 0xFFFF for none. The mod sends
  the triangle FFX tied each vertex to. Picking the nearest of the whole patch instead put 292 of the 2465 cloth vertices of
  c001 to c004, w001, w014 and w083 on another sub-group's cloth, and held Auron's coat split shut. A vertex follows the point
  of its triangle nearest it at rest and keeps its offset from there, which turns with the cloth; a painted segment naming none stays rigid, as Tidus's field hair (c001 segments 1 to 3).

## Where our solver still differs from FFX's

- The limit a fast move passes isn't halved in the frame a motion starts.
- Yuna's two colliders raised for a few seconds of story 0x531 to 0x53D in room 0x107 aren't followed.
