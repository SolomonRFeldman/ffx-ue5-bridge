# `.chr` files

Notes on `*.chr` - the legacy, pre-Phyre binary format that actually backs live character data,
found and reverse-engineered from `FFX.exe` directly (no symbol names/PDB for any of this - names
below are ours, not the original developers').

## Where they live

Not part of the modern Phyre asset tree (`extraction/ffx_data/gamedata/ps3data/...`, see
`phyre-clusters.md`) at all - a completely separate legacy data root, holding for example:

```
chr/pc/c001/mdl/c001.chr
chr/pc/c001/mdl/_c001.chr
```

One directory per character/monster (865 `.chr` files total across `chr/pc`, `chr/mon`, etc. in
the extracted tree), mirroring the modern `chr/pc/c001/mdl/d3d11/c001.dae.phyre` layout one level
up (no per-platform subfolder, no vendor extension chain).

Most characters have two files: `<id>.chr` and `_<id>.chr` (underscore-prefixed). For c001 these
differ meaningfully - not just a duplicate (see below).

## Confirmed live, not debug-only (2026-08-02)

This was the open question going in: is `.chr` actually used by real gameplay, or a leftover/
debug-viewer-only artifact? Settled by tracing the caller chain:

- `Ch_Allocate` (`FUN_00825010`, named via its own `"SG:Ch_Allocate %s:%s\n"` debug string) is the
  function that spawns a live character. It allocates its result in strides of `0x880` bytes -
  **exactly** the size of Fahrenheit's already-mapped `Actor` struct (`actor.cs`) - and the
  allocated object *is* an `Actor*`.
- `Ch_Allocate` calls `FUN_00825ac0(chr_id)` - the `.chr` loader - as part of every character
  spawn, before anything else meaningful happens to the new `Actor`.
- The result is stored at `Actor + 0x1C4` (new field, not yet in `actor.cs` - see below).
- `FUN_00825ac0` has two branches: a debug/viewer branch (synchronous read via the literal path
  `"%s/mdl/%s.chr"`, gated behind a debug flag) and the real gameplay branch (async, resource-ID-
  based streaming through `FUN_00840790`/`FUN_00829f70`/etc. - no explicit filename, chr_id is
  resolved to a numeric TOC index via `FUN_0082a6c0` instead). **Both branches converge on the same
  parser** (`FUN_008257e0` -> `FUN_00825f60`), so whatever the async path streams in is the same
  format as the named `.chr` file on disk, just fetched by index instead of by path.

New `Actor` field to add to `actor.cs`:

```
[FieldOffset(0x1C4)] public void* chr_resource_handle; // -> small 0x12C-byte handle struct, see below
```

## File format

A relocatable, sectioned binary blob - not a Phyre/RTTI type, no text header, no magic number.
Verified against `c001.chr`'s and `_c001.chr`'s raw bytes and against the loader's decompiled
logic (`FUN_00825f60`, `FUN_00825770`).

### Header (bytes 0x00-0x0F)

| Offset | Field | c001.chr | _c001.chr |
|---|---|---|---|
| 0x00 | self-check word (file offset of this header at authoring time; fixup compares it to the live load address to detect "already fixed up") | 0 | 0 |
| 0x04 | section count | 11 (0x0B) | 10 (0x0A) |
| 0x08 | unknown | 2 | 1 |
| 0x0C | unknown | 0 | 0 |

### Section table (bytes 0x10 onward)

`section_count` entries, 8 bytes each, `(offset: u32, aux: u32)`. `offset` is a byte offset from
the start of the file (0 = section absent); `aux` is usually an element count for whatever
`offset` points to. The table for `c001.chr`:

| # | offset | aux | Known semantics |
|---|---|---|---|
| 0 | 2256 (0x8D0) | 0 | Unknown - post-fixup hook calls `FUN_00827610(ptr)` |
| 1 | 172160 (0x2A180) | 2 | Unknown - post-fixup hook calls `FUN_0083cba0(ptr)`, the **same function used elsewhere to register/upload texture data** - likely embedded texture references, `aux`=2 plausibly meaning "2 textures" |
| 2 | 112 | 19 | Unidentified |
| 3 | 0 (absent) | 0 | Unidentified |
| 4 | 0 (absent in c001.chr; **128, aux=1 in _c001.chr**) | 0 / 1 | **Array of `aux` sub-pointers**, each independently relocated (see below) - shape matches an animation clip/channel array. Only `_c001.chr` populates it for Tidus. |
| 5 | 416 (0x1A0) | 5 | Unidentified |
| 6 | 436 (0x1B4) | 216 | Unidentified. `sec7.offset - sec6.offset = 864 = 216 * 4` - if contiguous, this is an array of 216 4-byte elements immediately followed by section 7. Unconfirmed. |
| 7 | 1300 (0x514) | 4 | Unidentified |
| 8 | 1316 (0x524) | 215 | Unidentified - 215 is a plausible frame count for an animation section, but not confirmed by any code path read so far |
| 9 | 2176 (0x880) | 72 | **Render/display config** - confirmed by field reads in `FUN_00825f60`: default alpha (`0x3f800000`=1.0), RGB shade defaults, a scale value, and a value used as `1000.0f / value` (frame-rate-like, but feeds a display timer, not confirmed as animation playback rate) |
| 10 | 0 (absent) | 0 | "Monster effect" data when present (`FUN_008257e0`'s `"SG:monster effect size %s=%d\n"` log) - absent for c001, a PC |

Bytes past the last section entry (`0x10 + section_count*8`) are `0x77` filler up to some data
region start - not yet mapped.

### Fixup pass (`FUN_00825770`)

Runs once, on first load, before any section is read. The self-check word holds the address the file was last
fixed up for. When the file sits elsewhere, every section with an `offset` has it moved by the difference, and
the word is updated, so a second call does nothing.

Every section's `offset` field is converted from a file-relative byte offset into a real pointer,
in place, exactly once. Sections 0, 1, and 4 get additional post-fixup hooks (see table above).

### Section 4's sub-pointer array (`FUN_00837820`)

Takes section 4's entry once its `offset` is a pointer. That leads to `aux` 32-bit values, each a file-relative
offset of its own, which are moved into pointers the same way.

One level of indirection deeper than every other section: section 4 is a pointer to an array of
`aux` more pointers, each independently relocated. This is the strongest structural lead toward
an animation clip list found so far - the shape (array of N sub-object pointers) matches what
you'd expect for "N animation clips", but nothing has confirmed the semantic meaning yet.

## Skeleton binding (`Actor+0x1C0` / `Actor+0x1BC`)

**Confirmed live (2026-08-02).** This is what actually reads `Actor+0x1C4` (the chr handle) after
spawn - traced via `get_function_callers` on the handle-parsing chain rather than the debugger.

`FUN_008260f0` (called from `Ch_Allocate` right after the handle is created, and again from
`FUN_00834820` - see below) binds the chr handle's **skeleton sub-object** onto the `Actor`.
After a name check of unidentified purpose, the pointer at the handle's `+0x4` goes into `Actor+0x1C0`. If the
actor has a descriptor array (`Actor+0x1BC`, stride 0x38) and the skeleton has bones (`s16` at `+6`), each entry
gets the address of its bone's descriptor, worked out by `FUN_00828c60` from the skeleton's bone array (`+0x10`)
and type code (`u16` at `+4`).

`FUN_00828c60` is trivial index arithmetic: `base + i * (type_code in [0x830,0x1314) ? 0x18 : 0x28)`
- it just picks one of two known per-bone-descriptor element sizes based on the skeleton's type code
and returns the i-th bone descriptor's address.

New fields to add to `actor.cs`:

```
[FieldOffset(0x1C0)] public void* skeleton_descriptor;      // -> {?, type:u16 @+4, boneCount:u16 @+6, ?, ?, ?, array:void* @+0x10}
[FieldOffset(0x1BC)] public void** bone_descriptor_pointers; // caller-allocated array[boneCount], stride 0x38, filled in by FUN_00828c60 above
```

This `{type, count, array-ptr}` mini-header shape (fields at +4/+6/+0x10 relative to some object)
recurs identically inside animation clips below - looks like a shared generic "tagged sub-block"
convention used throughout this whole legacy format, not something specific to skeletons.

## Bind pose (`Ch_GetRestPoseMatrices`, `FUN_00826c20`)

**This is the direct answer to "can we find the bind pose and verify it" - a named getter for it
already exists in the game's own code**, and it consumes exactly the `Actor+0x1C0`/`Actor+0x1BC`
skeleton fields bound above.

Each bone's descriptor holds a part count (`u16` at `+0x18`); bones with none are skipped. Every part has a
0x4C-byte matrix object, allocated when first needed and kept in an array at the descriptor's `+0x2C`. If the
skeleton's `s16` at `+8` is set, the matrix is filled from the bone's rest record by `FUN_006ed4a0`, then its
translation (`+0x30`, `+0x34`, `+0x38`) is multiplied by 1000. The record is at `+0x88` in the bone's entry of
the table at `Actor+0x328`, found by the bone table id, the descriptor's first `u16`.

So the actual bind-pose source data is a **0x160-byte-stride table of per-bone rest records**,
cached somewhere off `Actor+0x328` (not yet added to `actor.cs` - this is the next field worth
mapping), indexed by a per-bone ID stored as the bone descriptor's first `u16`. `FUN_006ed4a0`'s
exact copy semantics (what the 0x160-byte record and the 0x4C-byte output matrix object each
contain field-by-field) are not yet decoded - that's the concrete next step for actually reading
bind-pose transforms out, rather than just knowing where they live.

## Animation clips (`Ch_MotionSetupFcurve` / `Ch_SetMotionSeq`)

**This is the actual animation decoder** - found by first (wrongly) decompiling the RVA-style
addresses out of `call_5.g.cs` (`FhMethodLocation` uses the module RVA, e.g. `0x439C00`, which is
**not** the address Ghidra needs - Ghidra wants the absolute address from `functions.ffx.csv`,
e.g. `0x00839C00`, an 0x400000 difference matching the PE image base). Once decompiled at the
correct address, `Ch_MotionSetupFcurve` (`FUN_00839a00`) turned out to be exactly the "function
that decodes the anim file" hypothesized earlier - fed a clip pointer, it unpacks per-bone channel
data into runtime state on the `Actor`.

Clip object layout (relative to the clip pointer `clip`, all three array fields are **self-relative
offsets fixed up the same way `.chr` sections are** - `field += (int)clip`):

| Offset | Field |
|---|---|
| 0x02 | `s16` channel count (bone count animated by this clip - clamped against `actor->skeleton_descriptor` bone count at `+6`, i.e. clips are matched to a specific skeleton) |
| 0x04 | `s16` type/flags |
| 0x06 | `s16` extra/constant-channel count |
| 0x08 | self-relative offset -> `u32[]` bit-packed curve-type stream (2 bits per DOF-channel) |
| 0x0C | self-relative offset -> `s16[]` value/keyframe data stream |
| 0x10 | self-relative offset -> extra/constant-channel array (only resolved if `+0x06 != 0`) |

For every bone in the clamped channel count, **9 DOF-channels** are decoded (consistent with a
TRS-style representation: 3 translation + 3 rotation + 3 scale, or similar), each channel's 2-bit
type code selecting:

- `0` - constant `0.0`
- `1` - constant `1.0`
- `2` - a single fixed value, decoded via `FUN_00839e50` from the `s16` stream
- `3` - a **real keyframe curve**: no value is computed at setup time: the channel's cursor into
  the `s16` stream is stored, then the channel is threaded onto a linked list
  (`actor+0x74C` = list head) for per-frame evaluation later

Each decoded DOF-channel gets a runtime slot in a pool at `actor+0x748` (0x2C-byte stride, i.e. one
struct per DOF-channel, `bone_count * 9` of them).

`Ch_SetMotionSeq` (`FUN_00839c00`) is the "start playing this clip" entry point: sets up timing
fields on the `Actor` (start/end/current frame, loop flag) and calls `Ch_MotionSetupFcurve` with
the resolved clip pointer. `Ch_MotionGetFrame` (`FUN_008398e0`) is trivial - just returns
`actor+0x740`, the cached current-frame value that `Ch_SetMotionSeq` writes.

**Where the clip pointer comes from is still open.** One caller (`FUN_00828440`) is a dev/debug-only
path: gated behind a per-handle debug byte (`chr_handle+0xF8`), it builds a path
`/ffx/proj2/chr/data/<mtype>/<mname>/anm/<fname>.anm` and loads it via `FUN_0083aeb0` (a tiny
generic "load file, then call `FUN_0083c560`\[likely a generic fixup pass, distinct from the
`.chr`-specific one\]" helper) - **confirming `.anm` genuinely is the skeletal-clip file format**,
distinct from the menu/effect `.anm` files found elsewhere in the legacy data root (same extension,
different subsystem/content). No file matching this
`chr/data/*/anm/*.anm` dev-tree path exists anywhere in that root, though - the
dev tree (`/ffx/proj2/...`) wasn't shipped, so retail almost certainly resolves clips through the
same resource-ID async streaming path `.chr` itself uses, not a loose file. That resolution path
hasn't been traced yet.

**Confirmed live (2026-08-02) - the practical shortcut worked, no compression decoding needed.**
`Ch_ElemGetPos` (`FUN_00833d90`, cdecl `void(Actor*, int element_index, int use_matrix_ref, float*
out_vec3)`, verified via raw disassembly - plain `RET`, no operand, matching the auto-generated
stub's `Cdecl` label) was called directly from the mod (`DataSyncModule.log_elem_probe`, its own
address resolved via `FhMethodHandle`/`FhMethodLocation` - the auto-generated `call_5.g.cs` delegate
stubs have empty/wrong signatures and weren't used) for every element index of a live Tidus, every
15 frames:

- `element_count` (skeleton descriptor `+0xA`) reads `136` for c001 - covers all bones plus
  non-bone attachment points, consistent with exceeding the Phyre mesh's 53/79 bone counts.
- `elem[0]` matches `Actor.chr_pos_vec` exactly every sample, confirming index 0 is root/pelvis
  (same convention as `chr_optpos_vec[0]`).
- Elements 1-29 give distinct, small, physically plausible offsets from root that visibly shift
  frame-to-frame as the character walks - real animated per-bone positions.
- The same "several indices always identical" pattern seen in `chr_optpos_vec` recurs here (e.g.
  `elem[1]==elem[2]==elem[3]`, `elem[8]==elem[9]`) - almost certainly shared attachment slots.

So **we never need to crack the bit-packed keyframe compression at all** - the game has already
decoded it by the time `Ch_ElemGetPos`/`Ch_ElemGetMatrix`/`Ch_GetRootGlobalMatrix` are callable.
Streaming real per-bone animated pose to UE5 is now an engineering task (call these per actor per
element every frame, same pattern as the probe above), not a reverse-engineering one.

## Open questions / next steps

- Sections 0, 1 (probably textures), 2, 3, 5, 6, 7, 8 of the raw `.chr` file are structurally
  located but not semantically identified - no code read so far names what any of them actually
  holds. Given the clip-resolution finding above, section 4's sub-pointer array may or may not
  still be the animation-clip-list candidate - worth revisiting once the retail (non-debug)
  clip-resolution path is found.
- The small 0x12C-byte (300-byte) handle struct pointed to by `Actor+0x1C4` still has most of its
  fields unmapped beyond what's referenced above (`+0x4` skeleton sub-pointer, `+0xF8` debug flag,
  `+0xFC`/`+0x100`/`+0x104`/`+0x110`/`+0x114` motion-name-lookup fields seen in `FUN_00828440`,
  `+0x6C` raw blob pointer).
- ~~Find the per-frame update function that advances `actor+0x740` and walks the `actor+0x74C`
  fcurve list to produce evaluated bone transforms~~ - moot: `Ch_ElemGetPos` already exposes the
  evaluated result directly, live-verified against Tidus (see "Animation clips" above). No need to
  find or understand the evaluator internals to consume its output.
- **Next concrete step**: engineering, not reverse-engineering - stream `Ch_ElemGetPos`/
  `Ch_ElemGetMatrix` output for every live actor's every element into the shared MMF each frame
  (mirroring `DataSyncModule.log_elem_probe`'s call pattern), and drive `FFXActorSyncComponent`'s
  skeletal mesh bones from it on the UE5 side. Still open: map `element_count`'s 136 indices to
  actual bone names (trigger specific animations - weapon draw, attack - and watch which index
  moves distinctively, same method already proposed for `chr_optpos_vec` in `ffx-actor.md`), and decide
  whether `Ch_ElemGetPos` (translation only) or `Ch_ElemGetMatrix` (full rotation/scale) is the
  right call for skeletal driving.
- Map `Actor+0x328`'s 0x160-byte-stride rest-pose table and `FUN_006ed4a0`'s copy semantics to
  actually extract bind-pose transform values (translation is at output-object `+0x30/+0x34/+0x38`,
  scaled by 1000; rotation/other fields of the 0x4C-byte output object and the 0x160-byte source
  record are still unmapped).
- Find the retail (non-debug) clip-resolution path - how a `chr_id` + motion name/index resolves to
  a clip pointer without a loose `.anm` file, mirroring `.chr`'s own async resource-ID streaming.

## Function address reference (FFX.exe)

| Function | Address | Role |
|---|---|---|
| `Ch_Allocate` | `FUN_00825010` @ `0x00825010` | Spawns a live `Actor` (0x880 bytes); calls the `.chr` loader as the first step |
| (`.chr` loader, both branches) | `FUN_00825ac0` @ `0x00825ac0` | Debug-viewer branch: sync load via `"%s/mdl/%s.chr"`. Live branch: async resource-ID streaming. Both converge on the parser below. |
| (chr handle allocator) | `FUN_008257e0` @ `0x008257e0` | Allocates the 300-byte handle struct from a fixed pool, calls the header parser |
| (chr header parser) | `FUN_00825f60` @ `0x00825f60` | Calls the fixup pass, then copies select section fields into the handle struct |
| (fixup pass) | `FUN_00825770` @ `0x00825770` | Converts every populated section's file-relative offset into a live pointer |
| (section 4 array fixup) | `FUN_00837820` @ `0x00837820` | Recursively fixes up section 4's array of sub-pointers |
| chr_id -> TOC index | `FUN_0082a6c0` @ `0x0082a6c0` | Resolves a chr_id to a numeric resource index for the async streaming path |
| (skeleton bind) | `FUN_008260f0` @ `0x008260f0` | Binds a chr handle's skeleton sub-object onto an `Actor` (`Actor+0x1C0`/`Actor+0x1BC`) |
| (bone descriptor index resolver) | `FUN_00828c60` @ `0x00828c60` | `base + i*stride` for a bone descriptor, stride selected by skeleton type code |
| (chr resource hot-reload) | `FUN_00834820` @ `0x00834820` | Re-parses a chr handle and rebinds every live `Actor` using it - dev hot-reload path |
| `Ch_GetRestPoseMatrices` | `FUN_00826c20` @ `0x00826c20` | Builds/caches per-bone bind-pose matrices from the `Actor+0x328` rest table |
| `Ch_MotionSetupFcurve` | `FUN_00839a00` @ `0x00839a00` | Decodes a clip's bit-packed per-DOF-channel data into runtime state at `Actor+0x748`/`0x74C` |
| `Ch_SetMotionSeq` | `FUN_00839c00` @ `0x00839c00` | Starts playing a clip on an `Actor`: sets timing fields, calls `Ch_MotionSetupFcurve` |
| `Ch_MotionGetFrame` | `FUN_008398e0` @ `0x008398e0` | Trivial - returns `Actor+0x740` (cached current frame) |
| (dev-only `.anm` file loader) | `FUN_00828440` @ `0x00828440` | Debug path: loads `chr/data/<mtype>/<mname>/anm/<fname>.anm`, feeds it to `Ch_SetMotionSeq` |
| (generic load+fixup helper) | `FUN_0083aeb0` @ `0x0083aeb0` | `FUN_0083b250` (load file) + `FUN_0083c560` (fixup) - used by the dev `.anm` loader |
