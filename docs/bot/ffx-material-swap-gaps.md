# Material swaps on FFX's streamed meshes: what the runtime mesh lacks

A material swap keeps FFX's mesh and gives it a new material, over new textures or FFX's own live one. The mesh is read back from FFX's GPU
at runtime and built in UE5 with glTFRuntime, so it never exists as an editor asset. This page lists what such a mesh
lacks next to an authored one. Facts are from main, the UE 5.8 engine source and the glTFRuntime plugin
in the project (20260113); anything not measured is marked so.

## Bottom line

- **Skinned things lose nothing on lighting.** UE5 gives every skeletal mesh the same Lumen cards (a box around its
  bounds) and the same ray-tracing path, whether it was authored or built at runtime. Weapons, characters and props
  FFX animates light like an authored skeletal mesh would.
- **Rigid things lose the static-mesh features.** Realization always builds a skeletal mesh. A pillar or a rock that
  would be authored as a static mesh gets box cards, no distance field, a ray-tracing refit every frame and no Nanite.
  Building it as a runtime static mesh drops the skinning cost but gives no cards at all, so Lumen GI reads it as
  black until we add box cards ourselves.
- **Normal maps need FFX's mesh in the baking tools.** The builder gives these meshes MikkTSpace tangents, as UE's import
  does, but no export puts FFX's mesh in Substance or Blender yet.
- **The rest comes from the mesh being FFX's:** its UVs, its low-poly normals, its open backs and one primitive per
  model.
- **It works for any FFX actor.** A stand-in Blueprint with the streamed mesh component and a material is a swap; the
  Water Flan and the Dingo ran that way on 2026-12-17. See "A stand-in Blueprint with a streamed mesh" below.
- **When a swap is worth it:** the shape is awkward to model and skin, the material is most of the look, and FFX's
  outline holds up close. Solid objects are quick to model with their own bevels and bakes, and fur or feathers need geometry.

## What exists today

Realization (on main since 2026-11-24) streams the mesh:

- `RealizedGeometryMirror` (mod) reads a model's vertex buffers back from the GPU once per model, without a blocking
  Map, and publishes 'FXSK'. It withdraws it when FFX releases the cluster.
- `FFXRealizedMeshBuilder` (plugin) prepares the mesh and `UFFXRealizedMeshFactory` builds it as a `USkeletalMesh` with
  `LoadSkeletalMeshFromRuntimeLODsAsync`: one section per
  FFX segment, FFX's skeleton, positions, normals, one UV set, 4 influences, 16-bit weights. It passes MikkTSpace tangents and
  no vertex colour.
- `UFFXRealizedMeshComponent` puts one MID per section, for any FFX model. Weapons no mod replaces use it through
  `AFFXRealizedWeapon`; a mod's stand-in uses it directly.

A material swap reuses this path. The mod names a segment and supplies the material.

## Lighting: skinned vs static, not runtime vs authored

Lumen cards, distance fields and Nanite are all precomputed when a mesh is imported in the editor. A streamed mesh only
exists at runtime, so none of them is built for it.

| | Authored static mesh | Authored skeletal mesh | Streamed skeletal (realization) | Streamed static |
|---|---|---|---|---|
| Lumen cards | Fitted to the surface | Box around the bounds | Box around the bounds | **None** (box cards can be added) |
| Distance field | Yes | Never | Never | No (runtime add-on unevaluated) |
| Hardware ray tracing | Static BLAS | Refit every frame | Refit every frame | Static BLAS |
| Nanite | Yes | Editor build only | No | No |

Sources: `FSkeletalMeshSceneProxy::UpdateLumenCardsFromBounds` gives every skeletal mesh box cards marked "mostly
two-sided". `FSkeletalMeshRenderData` defaults `bSupportRayTracing` to true and glTFRuntime leaves it; glTFRuntime's
static path calls `InitializeRayTracingRepresentationFromRenderingLODs`. Distance fields come from
`FDistanceFieldAsyncQueue`, which only builds in the editor.

### Lumen cards

- Lumen doesn't shade the real mesh where a ray hits it. It reads the surface cache: small textures captured from a few
  flat cards placed around each mesh. Every bounce and most reflections come from it.
- An authored static mesh gets cards fitted in the editor, hugging its surfaces (the inside of an arch, the underside of
  a ledge), so each surface bounces its own colour.
- Every skeletal mesh, authored or streamed, gets six cards on its bounding box. The box faces are projected onto the
  mesh, so thin or concave shapes (a blade, a curled cloak) get smeared colour in bounce and reflections. UE accepts
  this for skinned meshes.
- **A runtime static mesh gets no cards, which is worse than the box.** A GI ray that hits a mesh with no surface cache
  returns black: `EvaluateRayHitFromCardSampleAccumulator` leaves `bValid` false and radiance 0. The mesh still blocks
  light but bounces nothing, so a bright, newly textured pillar darkens the floor around it. Reflection rays can fall
  back to shading the hit (`LumenReflectionHardwareRayTracing.usf` sends `!bIsRadianceCompleted` hits to the
  hit-lighting pass); GI rays don't.
- **Fix:** `MeshCardRepresentation::SetCardsFromBounds` is `ENGINE_API`, a static mesh LOD has a
  `CardRepresentationData` slot, and glTFRuntime's `OnPreInitStaticMeshResources` hook exists for this. That gives a
  runtime static mesh the same box cards as a skeletal one. Fitted cards need the editor's card builder; whether it can
  be called at runtime is **not checked**.
- Check in UE with the Lumen Surface Cache view mode: meshes with no cards show yellow.

### Distance fields

A small 3D texture per mesh holding the distance to its surface, merged into one global distance field of the scene.
Users in this project:

- **Lumen**: little. The project traces real triangles with hardware ray tracing; software Lumen, which traces distance
  fields, would lose more.
- **Sky-light DFAO**: off while Lumen is the GI method, as it is now.
- **Distance-field shadows**: per light, opt-in, mainly for soft distant shadows.
- **Niagara GPU particle collision** uses the global distance field, so rain, sparks, leaves and snow pass through a
  mesh without one. Weather mods and spell effects are where this shows.
- **Materials** that read distance to the nearest surface (shoreline foam, wet edges, contact blends) ignore the mesh.

Skeletal meshes never have a distance field. For a runtime static mesh, glTFRuntime's code mentions a
glTFRuntimeDistanceField add-on that builds one through the same hook. It isn't installed or evaluated.

### Nanite

- Built in the editor at import, so a runtime mesh can't be Nanite.
- Its raster savings don't matter at FFX's poly counts.
- **Displacement is the real loss.** Nanite displacement is how a material adds geometry (bulging stone, bark that breaks
  the outline); the project already uses it on terrain. A swapped mesh's silhouette stays FFX's polygons whatever its
  normal map does.
- Shadow-map caching: non-Nanite meshes still cast virtual shadow-map shadows, less efficiently. Skeletal meshes also
  invalidate their shadow pages every frame; a static runtime mesh doesn't.

### What that means for a swap

- **Skinned swaps** (weapons, character parts) lose nothing against a hand-made skeletal replacement: box cards, no
  distance field and no Nanite hold for both.
- **Rigid swaps** that only move as a whole (a cart, a door, a one-piece sword) are better built as runtime static
  meshes: `LoadStaticMeshFromRuntimeLODs` (or its async version) takes the same LOD data the builder already makes, and
  the mesh drops the skinning cost and per-frame refit. It needs the box-card hook or Lumen GI reads it as black. Even
  then it only matches a skeletal mesh, and still lacks particle collision, distance-based material effects and
  displacement.
- **The full static-mesh lighting** comes only from an authored asset, or from runtime builders not yet evaluated (the
  distance-field add-on, the engine's card builder).
- **Not measured:** the per-frame refit cost across many realized meshes.

## Normal maps and tangents

FFX's meshes carry no tangents (its shaders use no normal maps). `FFXMikkTangents` computes MikkTSpace tangents per
segment, with the engine's MikkTSpace library, and hands them to glTFRuntime as `Primitive.Tangents`, so its own
per-triangle guess never runs. The sign follows UE's import (`MikkSetTSpaceBasic`: bitangent = -(sign * cross(N, T))),
so a map baked against MikkTSpace in Substance, Blender or Marmoset reads as it does on an imported mesh.

MikkTSpace answers per triangle corner; corners sharing a vertex are summed into it rather than splitting the vertex,
since cloth and skinning index FFX's vertices. Where MikkTSpace would split (mirrored UV islands meeting), the seam
gets an averaged tangent.

Measured 2026-12-18 in bsil05_a (12 models, weapons included), the stored basis checked per triangle against the
UVs: tangent along +U on 99.8% or more, bitangent along +V on 96–100% (lowest, 96.2%, on the 7670-triangle model); UE's
own import of the flan (`SKM_WaterFlan`): 99.1% and 98.6%. The gap is the averaged seams. Cost, on the build's
worker, once per model build: 0.03–0.5 ms for weapons, 1.2–2.5 ms for 1400–3200-triangle creatures, 6.2 ms for
Kimahri (c004, 18 segments, 7670 triangles). No normal map has been tried on one.

To bake a normal map against FFX's mesh, a modder needs that exact mesh in their tools. The Source Library mounts chr
models (weapons included) in the editor, untextured and transient. Room geometry has no such mount.

## What FFX's mesh brings to a new material

- **Fixed UVs.** One set, packed as FFX's atlas: islands sized for FFX's texture resolution, seams where FFX painted.
  A new texture gets that texel budget. Detail beyond it needs triplanar, world-aligned or detail-tiled layers on the
  same UVs. Whether FFX mirrors or overlaps islands is **not surveyed**; where it does, unique bakes and normal maps
  break.
- **Low-poly normals.** Per-vertex normals over large triangles. A PBR highlight shows the interpolation that FFX's
  shader hid. A normal map can correct shading, not silhouette, and there is no Nanite displacement.
- **Open backs.** FFX's geometry is built for its own cameras: one-sided, with faces missing where no camera looks
  (the realized rooms needed one-sided materials for this). Shadows and light can pass through the gaps. Casting
  shadows two-sided trades that for other failures (FFX's sky dome turns into a lid).
- **One primitive per model.** UE sorts translucency per primitive, never per section, so a translucent swap
  (glass, crystal) mis-sorts against the model's other parts. Realized Valefor's wings drew over its tail.
- **No vertex colour.** The builder drops it, so it can't serve as a mask in the new material.

## Streaming gaps

- **Nothing precomputes.** The mesh exists only while FFX holds its cluster, so the editor-only builds (distance
  field, cards, Nanite) never run on it. This is the root of most rows above.
- **Late first show.** The readback takes a few ticks, then the mesh builds off the game thread
  (`UFFXRealizationSubsystem`: parse, bind, cloth, tangents and weapon points on a worker; glTFRuntime's async build,
  one at a time, through `UFFXRealizedMeshFactory`). The game thread keeps the geometry copy and the character source
  (0.4–2.4 ms, the source built on a model's first use) and glTFRuntime's finish (0.2–2.5 ms). Measured 2026-12-18 in
  FFX's own bsil05_a, two takes: Kimahri (c004, 7670 triangles) went from 12.3 ms on the game thread to about 3–5 ms,
  Valefor 4.9 to about 1.6, weapons 0.8 to about 0.6. glTFRuntime's parser start (255 ms, once per process) moved to
  the world's start.
- **Rebuilt when FFX reloads the cluster.**
- **No editor preview for room pieces.** A modder can't see a room segment with their material in the editor.

## Textures: new, or FFX's live one

A swap's material can sample its own textures, or FFX's live one. Realization already shares FFX's texture per segment
and sets it on the material's `FFXTexture` parameter, so a mod can build on FFX's art without shipping it.

- **FFX's patches come with it.** The flan's stomach acid is a flipbook stamped on its texture; the weapon material
  already stamps these patches, a still copy of the texture can't show them.
- **No mips.** `SceneTextureShare` clones only the top level (`GpuTexture` makes one mip), so a live texture can shimmer
  at a distance. FFX's file holds the full chain (m016: 349,552 bytes of texels, 10 levels at 512x512).
- **Colour and alpha only.** Normal and roughness have to be derived or shipped.
- **Placeholder in the editor.** There is no texture until FFX runs.

## What FFX drives through the material

A new material doesn't get these for free:

- **Texture patches** (blinks, flipbooks) swap regions of FFX's own textures. A new texture needs its own frames,
  keyed to FFX's patch state rather than FFX's pixels.
- **Fade alpha** (MaterialColour.a), **battle colour** (`MF_FFXBattleColour`) and **AlphaThreshold** come per draw
  and must be wired in.

## Swap vs new mesh

| | Material swap | New mesh |
|---|---|---|
| Shape, UVs, normals | FFX's | Authored |
| Animation | FFX's skeleton and clips, exact | Retargeted; grips and anchors to solve |
| Authoring | Material + textures on FFX's UVs | Model, UVs, rig, textures |
| Lighting, skinned things | Same as authored | Same |
| Lighting, rigid things | No distance field or Nanite; box cards (skeletal) or none until added (static) | Distance field, fitted cards, Nanite |
| Normal maps | MikkTSpace tangents; baking needs FFX's mesh exported | Work |
| Translucent parts | Mis-sort within the model | Authored as needed |

## A stand-in Blueprint with a streamed mesh

Scope: FFX actors a stand-in can claim, monsters first. Room geometry isn't an actor and stays out. A swap is then an
ordinary stand-in Blueprint, so claims, load order, hiding FFX's draws and placement all work as they do today, and the
modder can still add lights, Niagara or extra meshes beside the streamed one.

Worked example, the Water Flan (`chr/mon/m016`, ExampleRoomMod's `BP_WaterFlan`). Today it ships FFX's mesh as an FBX
import and FFX's texture unedited (pixel-identical to `m016.dds.phyre`). As a swap:

| Component | Settings |
|---|---|
| FFX Stand-In | claims `chr/mon/m016` |
| FFX Actor Placement | none |
| FFX Realized Mesh | Material: see-through. One slot, mesh 0 part 1 (stomach and mouth): solid |

The mod then ships two materials and no FFX mesh or texture.

### What is already there

- `UFFXRealizedMeshComponent` is Blueprint-spawnable, has a `Material` property, streams the mesh, plays FFX's clips on
  FFX's bones and applies FFX's live texture and patches. Extend it; a second component would duplicate it.
- The battle look (petrify, death) reaches every primitive of a stand-in as custom primitive data, so `MF_FFXBattleLook`
  and `MF_FFXBattleColour` work unchanged.
- Weapon trail points (14 and 1) go only on weapons; other models use those numbers for points of their own.

### Checked in battle (2026-12-17, bsil05_00)

- Water Flan, set up as above with ExampleRoomMod's own materials: matches `BP_WaterFlan` by eye through its idle. It
  shows in the battle transition as early as the Dingo FFX draws, and dissolves when killed.
- Dingo (`chr/mon/m009`) on `M_FFXRealizedWeapon`, which holds no Dingo texture: FFX's live texture arrives. It is lit by
  the scene, so it reads darker and more orange than FFX's own.

### In FFX's own rooms

In bsil05_00 with FFX's room, by eye: the Dingo fits well, the flan's jelly goes pale (cause unknown), and neither seems
to cast a shadow on FFX's ground.

### Only some of the time

`SetStandInClaiming` on the replacement subsystem turns a stand-in on or off until play ends, from the next frame. It
starts as Claims At Start on its FFX Stand-In says. Two places to call it from:

- **An actor in a room's level**, on at Begin Play and off at End Play. FFX's creature shows until the level has loaded,
  and if two rooms share a creature, one's off can come after the other's on.
- **A second stand-in that Adds to the same models.** It spawns beside the creature whether or not the first one claims
  it, so nothing runs while no such creature is there, and it can ask anything: which room, who lights it.

Checked 2026-12-17 with the streamed creature on only in bsil05_a (by the arena's name): FFX's own Dingo in bsil07_00, before
and after, and the streamed one in bsil05_00, also on the editor's first, slow load of the room. One stand-in claiming 39
monsters streamed the Dingo and the Condor of bsil05_01 side by side. A flan turned on where no `AFFXRoomLights` is left,
so where a mod lights the room, fell back to ExampleRoomMod's in bsil07_00. That check has to wait for the room's levels
(the test waits a second), so the flan visibly changes after the battle starts.

Not checked: turning an effect's or a spell's stand-in on or off.

### Materials and slots (2026-12-22)

With `Material` left empty the component dresses each part itself, in one of two materials the framework ships (built by
`ue5-tools/content/generate_realized_model_materials.py`):

- `M_FFXRealizedSolid`: masked, with FFX's alpha dithered below 0.9. Every part FFX doesn't blend, and blended ones that
  are mostly opaque.
- `M_FFXRealizedSeeThrough`: translucent at FFX's alpha. Blended parts with more than a quarter of their area sheer.

A part's sheer share is measured once, from FFX's live texture over the part's UVs, and logged as `[realized] ... % sheer`.
A picked `Material` or filled slot always wins.

`Material` goes on the whole model. `Slots` gives single parts their own, as on any UE5 mesh; an empty slot wears `Material`.
A slot names the model, the mesh and the part, a part being one FFX segment. **Pull Slots** on the component lists the parts
of the claimed models from Dump FFX's files and keeps the slots already filled. The dump is read in the editor only; a filled
slot naming a part the live model lacks logs an error. Whether a part is solid or see-through is its material's own Blend
Mode. The component adds no overlay and no depth copy: a mod that needs one makes it in its Blueprint.

Share of each part's area that FFX draws sheer (blended, alpha below 0.9), from the dump's UVs and textures:

| Model | Parts |
|---|---|
| Shiva (s004) | 1: 96%, 8: 93%, 4: 50%, 9: 5%, the rest 0-1% |
| Valefor (s001) | at most 9% in any part |
| Water Flan (m016) | 98-99% in all; FFX draws part 1 unblended, so solid |
| Shiva's ice and shawl (s017-s019) | 30-47%, mixed within the parts |

Compared by eye with FFX's window in bsil05_00, recorded at DLSS 58%, with the parts picked by hand (the automatic pick
gives Shiva the same three see-through parts):

- Shiva, solid with parts 1, 4 and 8 see-through: skirt and lace sheer without grain, skin and hair solid. The skirt is a
  little fainter, and the gold rings on its hem hang together where FFX's hang one per leg (cloth; same before slots).
- Valefor, dithered solid throughout: close to FFX, no grain seen in the video.
- Water Flan as in the table above: right without a depth copy, the jelly a little denser and the stomach fainter.

Limits: UE5 doesn't sort layers within a translucent part, and translucent parts cast no shadow by default.

Shiva's summon still differs from FFX: an ice Shiva on the way down is missing, and FFX repeats her face across the
shards where ours shows one. The repeated faces are missing mirrored too (2026-12-17).

### Everyone in a room (2026-12-22)

One **FFX Realized Actors** actor in a room's level realizes every FFX actor there that no stand-in replaces, with the
automatic materials, each where FFX has it. A battle map is a room of its own and needs its own.

- **Leave to FFX** lists the models that keep FFX's own look, e.g. `chr/mon/m009`. An entry that isn't a model logs an error.
- **To change one actor**, make an ordinary stand-in Blueprint with `FFX Realized Mesh`. Its claim beats the room's default.
- **They are replacements that any mod's stand-in beats.** A realized body has the hand points (4, 5, 14, 15), the last three turned to the
  standard's axes (`FFXRealizedHold`), and anything realized attaches to whatever body holds it.
- **FFX's own effect on a held item stays where FFX draws it**, such as the Kilika sphere's glow: a little behind on a realized body, and
  off the item on a body of other proportions. A bound level effect could follow, as FFX says which actor and bone it is on
  (`FpBind`), but its draws don't say which effect they are of, and `UFFXEffectPlacementComponent` puts its stand-in at FFX's place too.
- **FFX draws a model until its mesh and all its materials are ready.** One that can't be realized stays FFX's. Until then it counts as no replacement.
- **Several mods**: the highest one with the actor in that room decides. Rooms of equal priority join their lists.

Checked live 2026-12-22, beside FFX's window, with ExampleRoomMod:

| Check | Result |
|---|---|
| bsil05 field and bsil05_00 battle, sun and rain | Lit by the room; ExampleRoomMod's own stand-ins keep their models |
| Dingo in Leave to FFX | Keeps FFX's look, everyone else realized |
| Kilika sphere, Tidus replaced | Sphere, its glow and the hand stay together (before held items attached; not run since) |
| Kilika sphere, Tidus realized | Same |
| bsil01 arrival, frame by frame | Nobody missing or doubled |
| bsil01 treasure chest and save sphere | Match, the save sphere's glow in place |
| Water Flan, Dingo | Dissolve when killed |
| Shiva's entrance | The two faults above remain |

### Next, when something needs it

- **`MF_FFXTexture`**: FFX's live colour and alpha with the patches stamped, taken out of
  `generate_realized_weapon_material.py`, so a modder can drop it into any material. Without it blinks and flipbooks
  on the texture don't show.
- **Showing which part is which** in the editor. Slots carry numbers only.
- **Full mip chain** in the texture share.
- **Weapons.** The turn onto the standard grip (`FFXRealizedHold`) is done by `AFFXRealizedWeapon` and `AFFXRealizedActor`, so a Blueprint using only the component
  would sit wrong in the hand.
- **Party members.** Effects hang on `FFX_` points, of which the streamed mesh places only the hands' on a character.
- **Rigid pieces as runtime static meshes**, with box cards from `SetCardsFromBounds`; then the distance-field add-on
  and the engine's card builder.

### Not checked

- A streamed creature fading out.
- The other flans: m017-m021 share m016's UVs, so one Blueprint could claim all six. The mask was made from m016.
