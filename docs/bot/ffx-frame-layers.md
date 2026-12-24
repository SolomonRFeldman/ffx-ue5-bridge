# FFX's frame as layers

How FFX builds one rendered frame, in order, and how a draw can be told apart by the layer it belongs to.
The aim is a layer stack UE5 rebuilds frame by frame, where each layer is either mirrored from FFX or
replaced by a UE5 stand-in in FFX's own position.

Addresses are FFX.exe in Ghidra (image base 0x400000); the mod's RVAs are address - 0x400000.

## Threads

The game thread runs the frame body and queues render work; a render thread issues the D3D draws and
Present, one frame behind. Frames are delimited by Present on the render thread.

## The frame body: `FUN_00820ae0` (game thread)

Stages in submission order (labels are what each call is known or believed to do):

1. Mode checks. One branch jumps straight to the frame's tail and skips every stage below up to the UI;
   the battle results (Exp) screen is drawn this way: no scene, no filter pass, only its UI on FFX's clear.
2. Scene passes: the per-camera loop (`FUN_007bc110` / `FUN_007bbd00`), effects and shadows.
3. `FUN_0076ef80`.
4. The filter pass, `Sg_DrawFilter` (`FUN_0082c0c0`): walks the five filter slots (mask 0x1300704,
   slots from 0x1300708, 16 bytes each) and queues one full-screen fade quad per fading slot. Called every
   frame that reaches it; draws nothing for slots at zero opacity.
5. `FUN_0082ce90`.
6. The 2D interface: menus, battle HUD, dialogue (`FUN_00642f80`, `FUN_00908550`, `FUN_00872ca0`, ...).

`FUN_00821a40(n)` between stages only adds the elapsed time to profiling bucket n; it marks nothing.

## The fade draw

`Sg_DrawFilter` -> `FUN_00639240(r, g, b, a, blend)` -> `FUN_006ae650` -> render queue append
`FUN_006ade20(data, size, key 0x1001, callback FUN_006ae5b0)`. When its stage runs (on the game thread, inside
the recording) the callback records a full-screen quad through `FUN_00697490`, which the render thread draws with the effect constant `ScreenFadeColor`, the `Screenfade`
main shader (id 32 in `FfxMainShaderTable`). Blend 0x10 (ColourOverlayAdditive) and 2 pick other blend
states. Zero alpha draws nothing.

Measured 2026-11-26 (Besaid field and battle): every frame with a fade has exactly one `Screenfade` draw,
and the 2D interface follows it. On the results screen there is none, while the slot table still holds
FadeOutToBlack at full strength: the slot state is not proof the fade was drawn.

## Recording and replay

Measured 2026-11-26: `FUN_00668930` and every stage runner below run on the game thread (managed thread 2),
once per frame; the D3D draws come later from FFX's "RenderThread" (managed thread 5). `FUN_00668930`
records the frame through Phyre's render interface: each appender (`FUN_005b3df0`..`FUN_005bc360`)
reserves a 0x48-byte slot in a command ring with `FUN_00613e10(0x48)`, fills it, and writes its kind last.
The render thread (`FUN_00616010`) pops recorded chunks from a 16-entry ring and replays each through
`FUN_00615550` linearly, so the D3D order is the recording order, unsorted, with no frame markers.

So a game-thread hook knows which stage is recording, but not which D3D draw that becomes. A stage can be
carried across by recording our own callback command (kind 0x2c, which the replay calls in place) at each
stage boundary.

Field frame as replayed (Besaid, D3D draws labelled by main shader): `Prerendered` backdrop, `Chry0shadow`,
`Hdao` x6, `Glow` x13, `Screenfade`, `Blendframe`, `Brightness`, `Screenfade`, then the UI. A frame can hold
two `Screenfade` draws.

## The frame recording: `FUN_00668930`

Called from `FUN_00642bb0` on the game thread. It records the frame as a fixed sequence of stages.

**Delegate stages.** Game-thread code queues render work in FFX's "RenderDelegationHelper" (`[0x00ccca98]`):
an insertion-ordered list of `{data, buf, size, key, callback}`, never sorted. The key is a stage bitmask
(bit 0: drop the entry once run). One runner per bit walks the list and calls the matching callbacks:

| Bit | Runner |
|-----|--------|
| 0x8 | `FUN_006ada20` |
| 0x10 | `FUN_006ad8c0` |
| 0x20 | `FUN_006ad970` |
| 0x40 | `FUN_006ad810` |
| 0x80 | `FUN_006ad6b0` |
| 0x100 | `FUN_006ad760` |
| 0x200 | `FUN_006ad2d0` |
| 0x400 | `FUN_006ad600` |
| 0x800 | `FUN_006ad380` |
| 0x1000 | `FUN_006ae450` (fades; writes a pass value into each entry first) |
| 0x2000 | `FUN_006adb80` |
| 0x4000 | `FUN_006ad430` |

All are called only from `FUN_00668930`. By call-site address the order is 0x8, 0x10/0x20, 0x4000, 0x40,
0x100/0x200, 0x2000, 0x80, 0x400/0x1000, 0x800 (inferred from addresses; the function branches heavily by
mode, so the per-mode order is not yet traced).

**Named passes.**
- Movie: when the player singleton is playing or opened and `0x112a008` is set, `FUN_00653960` runs first.
  3D follows on top only in overlay mode (`0x112a00c` or `FUN_0076f0c0`, with `0x1340844 == 1`).
- Fade: the 0x1000 stage; `FUN_00697490` is also called directly when no 0x1000 entry ran.
- 3D scene: the mesh command list, `FUN_00615550` (via `FUN_00614710` -> `FUN_00616010`). It walks
  0x48-byte commands: kind 1 and 2 draw a mesh segment (`FUN_006144f0`, `FUN_00614610`; the mod hooks
  both), kind 3 draws through `FUN_00592b00`, kind 0x2c runs a callback, others go to `FUN_00614c60`.
- 2D interface: the UI walker `FUN_0067e990` has no direct callers; probably a delegate callback or a
  vtable call. Not traced.
- Iggy: not traced; the mod's draw probe reads its context at `0x16858b4`.

## Telling a draw's layer (measured 2026-11-26)

The delegate stages record none of the visible field draws. What does work: hook Phyre's command reserve
(`FUN_00613e10`) on the game thread, find the frame recorder's own call on the stack, and record a kind-0x2c
marker whenever that call changes. The replay runs the markers in place, so every D3D draw knows which recorder
call produced it. Markers are safe inside an open pass; in field, battle, results, movie, title and save list
none failed and FFX stayed up.

Finding the call: walk the stack *down* from the recorder's frame and take the first return address into
`FUN_00668930` that follows an E8 call. Walking up from the reserve finds stale ones first: the recorder pushes
arguments for some calls and not others, so an earlier call's return address can sit below the live one, inside
the callee's uninitialised locals. Measured on the field minimap: `FUN_005bc060` called with four arguments left
its return address in `FUN_00650340`'s locals, and the bottom-up walk tagged the minimap panel with it.

The mesh draw `FUN_005b9a90` reserves its data in the data ring, then writes its draw commands without the hooked
reserve, so it marks its layer on entry too. `FUN_005bc060` (set viewport, command kind 4) and `FUN_005bbdc0`
(set scissor, kind 5) are state only.

Recorder calls by what they draw (Besaid field, battle, results; Overpass movie; title, save list):

| Callee | Draws | Layer |
|--------|-------|-------|
| `FUN_00653960` | `Video` (and its own fade quad) | Movie; when it runs, no scene is recorded |
| `FUN_006e7f00` | movie skip prompt (`Menudefault`) | 2D interface |
| `FUN_005bada0` | sets the render target (52 callers, also outside the recorder) | Scene |
| `FUN_006507d0` | `Prerendered` backdrop | Scene |
| `FUN_0064fbb0` | mesh lists: `DefaultLit`, `ChrLit`, `Water`, `UvAnimation`, `Chry0shadow` | Scene |
| `FUN_00695ba0` | `Hdao` | Scene |
| `FUN_00694f10` | `Glow` | Scene |
| `FUN_00650670` | the transparent pass: effects (`Vfx*`) and transparent meshes | Transparent |
| `FUN_00650ea0`, `FUN_006538d0` | effects (`Vfx*`) | Scene |
| `FUN_006d4e20` | battle swirl's snapshot of the frame its glass breaks, once as the swirl starts | Snapshot |
| `FUN_006d5680` | battle swirl veil and glass (`Brokenscreen` shards), after the fade that paints the arena out | Transition |
| `FUN_006c5410` | `Blendframe`, at two call sites (see Screen filters) | Blend |
| `FUN_006c4cf0` | `Blur`'s zoom trail (see Screen filters) | Blend and Hold, from its own calls |
| `FUN_00695440` | `Brightness` | None: the setting is forced neutral, so it adds nothing; UE5 owns brightness |
| `FUN_006531b0` | `Vfxdttspecial` distortions over the frame held in `rt+0xa8` | Distortion |
| `FUN_00697490` (direct), `FUN_006ae450` (0x1000 runner) | `Screenfade` | Fade; called at seven points, before and after the UI |
| `FUN_00650cb0` | menus, battle HUD, dialogue, subtitles, results (`Menudefault`, `Optimizedfont`) | 2D interface |
| `FUN_00a267f0` | field minimap, last in the recorder | 2D interface |
| `FUN_00650340` | field minimap's panel and route meshes, stencilled and scissored to the panel | 2D interface |
| `FUN_00652a10` | sphere grid: its own targets, `Abmapshader*` meshes, `Menudefault*`, `Optimizedfont` | 2D interface |
| none (recorded after `FUN_00668930`) | Iggy menus (save list), transition `Copybuffer` | Iggy main-target draws are interface |
| `FUN_00692c40` | full-screen `ColorBuffer` blit (at 0066adca: the scene onto the backbuffer) | Hold when it writes a held frame; otherwise target setup |
| `FUN_005bc060`, `FUN_005bbdc0` | viewport, scissor | target setup, not a layer |

The fade quad also runs nested inside other calls (the movie call, the battle effects call), so a fade is told
by `FUN_00697490` itself, not by the recorder call. It draws the colour at `this+0x1238c` (r, g, b, a floats) with
the blend at `this+0x1239c`, and draws nothing at zero alpha: each fade layer can carry FFX's exact colour.

Corrections to earlier notes: the results screen does draw a fade quad on its first frames (direct call), then
none; the save list's Iggy draws come after a fade, so they sit over it.

## Screen filters

`rt` is `[renderer+0x10cc]`, the renderer's targets; `rt+0x8c` is the frame being drawn. FFX holds frames across
frames in `rt+0x1232c`, `rt+0xa8` and `rt+0xac` and copies into them with `FUN_00692c40(rt; ctx, sourceTexture, target, ...)`,
an opaque `CopyBuffer` blit. A target is `{texture, notReady}`.

Blendframe (`FUN_006c5410`, on the `FUN_006c5130` singleton) copies the frame into `rt+0xac`, then draws one opaque
quad: `Base * w + Frame * (1 - w)`. `w` is the float at `+0x5c` (`FUN_006c5600`); Base is the texture
`FUN_006c5570` last bound. It draws only while `+0x58` is set and skips its first frame (`+0x59`). Two users share it:

- Its own filter (slot 1, `FUN_0082bee0`): base `rt+0x1232c`, weight `0x130071e`/128. Drawn at `0x66a3ec`, after the
  swirl glass; afterwards the recorder copies the finished frame back into `rt+0x1232c` (`0x66a529`), so it is a
  feedback trail.
- The crossfade (slot 0, `FUN_0082bdf0`, flags `rt+0x123ba`/`0x123bb`): the frame is captured into `rt+0x1232c`
  (`0x66a23a`) or `rt+0xa8` (`0x66a438`); the second draw (`0x66a616`) lays the held frame `rt+0x12408` over at
  `*[rt+0x123bc]`/128.

UE5 replays the copies (Hold) and the draws (Blend) as layers, keeping its own held frames (`FFXHeldFrames`). Over
UE5's world they advance every UE5 frame, as the world moves at UE5's rate: a blend that feeds back (its frame is held
again later in the same frame) compounds its weight, colour and zoom by the FFX frames one UE5 frame spans, so a trail
lasts as long in seconds as in FFX. Over FFX's own pixels, which change only with FFX's frames, every drawing of an FFX
frame starts from the held frames as the previous FFX frame left them.

A held frame copied over the frame (`FUN_00692c40` into `rt+0x8c`) is a Blend at full weight.

Blur (`FUN_006c4cf0`, singleton `[0xcdebfc]`, one request at a time, gated on `+0x28`) is a radial-zoom feedback
trail over its accumulate target (`+0x18`). Mode 0 copies the frame there on its first frame, then each frame its zoom
pass (`FUN_006c4290`) draws the trail over the frame, sampled through the UvScaleBias it hands `FUN_006c4730`
(`1/s` and `(1 - 1/s) * centre`, in quad texcoords with y up), alpha raised to at least 0.85, times OutputScale
(`+0x5c` floats on the pass object), blended SRC_ALPHA/INV_SRC_ALPHA, or SRC_ALPHA/ONE when `+0x84` is 2; then the
frame is copied back into the trail. Mode 1 copies the trail over the frame. The zoom pass is a Blend with that
sampling; the copies are Hold and Blend like the renderer's own.

Not covered: `BlurEffect` (`FUN_006c3970`, called at `0x66a463` just before Blur), a ping-pong blur over its own
buffers.

Brightness (`FUN_00695440`) adds `(rt+0x12328 - 50) / 100` to the frame; the mod forces the setting to 50, so it adds nothing and is not mirrored.

Distortion: when the frame has DttSpecial meshes (`+0x3854`), the recorder copies the frame into `rt+0xa8` (on the
stage's first frame, and every frame unless `+1` or `0x12e9628` is set; also in room 0x2c2 with `0x12e9640`), then
`FUN_006531b0` draws them sampling that copy. The intro's "F F X" ring copies once and holds it, so UE5's held copy,
not its previous frame, is what keeps the ring from feeding back.

Frame-copy effects: an effect material binds a held frame as artwork through the material binder (`FUN_006a3b50`):
"FrameBuffer" is `rt+0xa8`'s texture, "D3D11FrameBuffer" and TargetTexture are `rt+0xac`'s. Before the transparent
pass the recorder copies the frame into `rt+0xac` only while `0xcec19c` is set (`FUN_0071dbd0`, a script command);
otherwise `rt+0xac` keeps whatever was copied there last. A texture object keeps its shader resource view at `+0x30`,
so the mod tells which held frame a draw samples from its bound view, and UE5 samples its own copy of that frame. The
intro logo's gold-lit "F F X" samples `rt+0xa8`, the ring's held copy.

## Layer kinds

| Kind | Recognised by | UE5 side |
|------|---------------|----------|
| Movie | recorder call `FUN_00653960` | mirrored |
| Scene | every other recorder call | UE5 world; in UI rooms painted layers are mirrored and only 3D models show UE5's world |
| Fade | `FUN_00697490` on the stack | UE5 cover from the quad's own colour |
| Snapshot | recorder call `FUN_006d4e20` (draws only on the swirl's first frame) | UE5 holds its frame as composed so far, as one more held frame, until the next swirl |
| Transition | recorder call `FUN_006d5680`; carries the veil's alpha (`[+8]`) | UE5 black veil, then the effect renderer's transition batches sampling the snapshot |
| Blend | `FUN_006c5410` itself; carries its weight (`+0x5c`) and base held frame | UE5 lays its held frame over the frame at that weight |
| Hold | `FUN_00692c40` writing a held frame; carries source and destination | UE5 copies its frame, or a held frame, into its own held frame |
| Transparent | recorder call `FUN_00650670` | UE5's effect renderer draws the pass's effects there, after the holds before it; frame copies sample UE5's copy of the held frame each draw names |
| Distortion | recorder call `FUN_006531b0` | UE5's effect renderer draws those effects there, frame copies as in Transparent |
| 2D interface | `FUN_00650cb0`, `FUN_006e7f00`, `FUN_00a267f0`, `FUN_00650340`, `FUN_00652a10` | mirrored |
| Iggy | recorded after the recorder, Iggy main target | mirrored; its offscreen draws (masks, cached surfaces such as the autosave chocobo) are not, as their main-target composite brings them in |
| ImGui | Fahrenheit's ImGui callback | mirrored |

A kind's draws come in several runs in one frame: the scene's recorder calls before the transparent pass and after
it are separate Scene runs. After the intro logo fades out, a scene effect drawn after the transparent pass is a black
quad over the whole frame, so the logo's glows stay under it until "Executive Producer". Each marker that changes the
kind starts a run; the layer and every draw in it carry the run's number, and UE5 draws each run's effects at its own
layer, over UE5's world or, in UI rooms, over the mirrored painted layers. A Scene run without a layer draws its
effects under all of FFX's layers.

UE5 takes a frame's effects with its layer list, mirror and camera, by FFX's frame number: the mod publishes every
frame's effects stamped with it, identical ones too, and UE5 waits once (cap 50 ms) for both of the number it composes,
showing a frame's layers only with its own effects; when either misses, both stay the last frame's. A frame whose effects FFX overwrote before UE5's reader copied them shows none, without waiting; a frame whose layer list the mod never published keeps the last frame's show, also without waiting (a later frame's list is already out). Effects from another frame would place the black quad and the logo's glows with another shot's camera at the cut to the credits.

A frame's base is FFX's black clear. UE5's world replaces it only on frames with a Scene layer UE5 renders itself;
on every other frame (title, menus, movies) the compositor clears to black first, so the mirrored layers' partial
alpha doesn't let the room level's sky show through as a pale film.

The compositor (`FFXLayerCompositor`, a pass after UE5's tonemapper) lays every layer over UE5's world in FFX's
order, asking the effect renderer for each layer's effects in its slot, so a mirrored layer FFX draws before the Scene layer ends up in front of it. Open: overlay-mode movies, where FFX's 3D goes over the movie, show the movie over UE5's world.

Only the Scene layer is UE5's world: the scene capture skips draws of every other layer, so the minimap's route
meshes don't turn into world geometry.

The base level, `/Game/FFX/Levels/RoomBase`, streams under every room and carries the default lighting, FFX Room Lights (FFX's own
character lighting as real light: its room rig as three directional key lights and a sky light carrying the rest, its
script point lights, the walkmesh's shade as a light function on the keys with its average on the sky and point
lights, its character fog and a post process with no filmic tone curve); a room level replaces it by claiming Lighting in its FFX Replacement. Anything atmospheric acts on the mirrored pixels
too: height fog covered the title's art, which the scene mirror places at the far plane, and the default bloom
lifted the mirror's shadows (measured 2026-11-26). The base project's levels claim no FFX shapes, so FFX's own sky
and sea come through the scene mirror until a mod replaces them.

Exposure: RoomBase fixes it at EV 0; a room level claiming Lighting brings its own, usually auto exposure. Both mirror
materials (`M_FFXSceneOpaque`, `M_FFXSceneTransparent`) divide FFX's colour by eye adaptation, so mirrored pixels keep
FFX's brightness under any exposure, and at EV 0 the divide is 1. In ExampleRoomMod's bsil05_a (2026-12-17) auto
exposure had lifted mirrored Shiva about 1.3x; with the divide her torso is within a few levels of FFX. FFX's pixels
still feed the exposure meter: a metering mask (`FFXExposureMask`, since removed) was turned down for its cost
and complexity. Without it a shot that is almost all FFX can push exposure toward the room's limit, so the room's own
pixels would pop when the camera cuts back; not seen in bsil05_a, Shiva's crystal close-ups included. The divide
doesn't undo local exposure: mirrored hair stays lighter than FFX's there.

The mirror's quads are drawn in UE5's base pass, at UE5's render resolution and with the upscaler's jitter. That gives
FFX's scene its depth in UE5's world, and Single Layer Water, which copies the scene right after the base pass, needs it
there; but the upscaler flickers and softens FFX's edges. So `FFXSceneRestore` puts FFX's own full resolution pixels back:
- Before depth of field, `FindShown` finds the rendered pixels that show the mirror, and subtracts the light the mirror's
  materials emitted from the scene's to get exactly what UE5 laid over it (fog, rain, water).
- Right after the upscaler, ahead of glow and the tonemapper, `Restore` writes FFX's pixels plus that light, and the
  depth FFX's effects are tested against. Where UE5 covers the mirror by more than a haze, the upscaled frame stays.
- It uses the exposure the base pass used, the frame before's, so FFX's pixels lag while auto exposure moves.
- 1440p, 2026-12-21: 0.21 ms in a painted room (guad02), 0.13 ms in ExampleRoomMod's bsil05 battle, the glow downsample
  it makes UE5 redo included. Restoring after the tonemapper instead cost about twice that, and had to estimate the fog.
- Where UE5's depth of field is on, nothing is restored: FFX's sharp pixels would undo the blur.

FFX blends whole characters, weapons, plants, walls and painted rooms for their soft edges, and they still write depth. Two
depths tell UE5 where they are:
- FFX's effects are tested against FFX's own depth as its scene ends (`SceneMirrorDrawnDepth`), or UE5's surface where that
  is nearer. FFX draws no blended surface after an effect (counted 2026-12-23 in bsil05, bsil01, mtgz03, guad01 and a battle
  with a summon: none), so it is what FFX tests them against itself. The mirror makes an unblended draw that only tests
  depth write it too, which FFX's own wouldn't have; none was drawn in bsil01, bsil02, bsil05, guad01 or a battle.
- UE5's own fog, water, effects and surfaces go by the opaque depth, which would lack those draws and leave them see-through
  layers. So the mirror puts their solid pixels into it too (`SolidPixels`). Which those are is measured, never told by the
  shader: each draw is replayed for the alpha FFX gives it, then again into the depth where that is at least 0.9. Glow
  layers, which only add light, never go in. Without this, UE5 hazed a wall of bsil05 as if it were 10,000 km away.

A draw FFX fades whole (`MaterialColour.a` below 0.9, `MaterialFade`) has no solid pixels, and the mirror marks where
it is. In a room UE5 replaced there is only the clear colour behind it, so UE5 blends it over its own surfaces there.

UE5 takes the scene mirror's depth as both its coverage and its distance, so a mirrored draw that tests depth without
writing it would vanish: Besaid's sea is one (a Water draw). The mirror replays such draws writing depth into its own
depth buffer; FFX's render is untouched. Character shadows (`Chry0shadow`) are left out, as they lie on other surfaces.

The mirror starts each frame from FFX's own clear colour for the scene's target, as FFX's sky fades into it at the
horizon (Besaid's is pale blue, 0.741/0.827/0.953). A sky can have a hole that shows it plainly: Gagazet's has no top, seen
in the Seymour Flux scene (room 285). While the room keeps FFX Room Lights, `M_FFXSceneOpaque` shows it wherever FFX drew
nothing, behind everything of UE5's. The scene layer also renders offscreen: character shadow maps
are drawn with `ChrLit` into 4096x4096 targets. Only draws into a target of the swap chain's size are replayed, so
those stay out of the mirror and never pick its clear colour.
