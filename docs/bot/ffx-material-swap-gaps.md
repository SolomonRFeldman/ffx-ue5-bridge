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
- `FFXRealizedMeshBuilder` (plugin) builds a `USkeletalMesh` with `LoadSkeletalMeshFromRuntimeLODs`: one section per
  FFX segment, FFX's skeleton, positions, normals, one UV set, 4 influences, 16-bit weights. It passes no tangents and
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
and sets it on the material's `Texture` parameter, so a mod can build on FFX's art without shipping it.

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
| Streamed mesh `Body` | Material: core. Overlay Material: jelly |
| Streamed mesh `JellyDepth` | Material: depth. Custom depth only, as today |

The mod then ships three materials and the core mask, and no FFX mesh or texture. Both streamed meshes share one
built `USkeletalMesh` (the subsystem builds each model once).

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

Checked 2026-12-17 with the streamed creature on only in bsil05_a (`GetRoomName`): FFX's own Dingo in bsil07_00, before
and after, and the streamed one in bsil05_00, also on the editor's first, slow load of the room. One stand-in claiming 39
monsters streamed the Dingo and the Condor of bsil05_01 side by side. A flan turned on where no `AFFXRoomLights` is left,
so where a mod lights the room, fell back to ExampleRoomMod's in bsil07_00. That check has to wait for the room's levels
(the test waits a second), so the flan visibly changes after the battle starts.

Not checked: turning an effect's or a spell's stand-in on or off.

### See-through

FFX blends both the flan and Valefor, mostly at threshold 0, and Shiva's veils share a texture with her skin, so no creature
or segment can be called see-through as a whole. Each pixel decides, from what FFX draws live:

| Pixel | Drawn |
|---|---|
| In a segment FFX doesn't blend (the flan's stomach) | Solid |
| Blended, alpha 0.9 or more | Solid |
| Blended, alpha below that | Real transparency at FFX's alpha, the model's nearest surface only |

The mod publishes whether FFX blends each segment ('FXLK' v4), and the component passes it to its materials as `Blends`. A
`See Through Material` on the component is drawn over `Material` as a per-slot overlay with the same texture, patches and
tint; a copy of the mesh in custom depth alone tells it the nearest surface. Empty, the component draws as before, so weapons
are unchanged. The two materials exist only in the throwaway `SwapTest` mod (`Tools/make.py`).

Checked in bsil05_a, DLSS at 58%: Water Flan, Valefor and Shiva's summon, same two materials, no grain and no wing drawn over
the tail. Dither was tried first: good on Valefor, a visible mesh on the flan and on Shiva's veils.

Side by side with FFX's window in FFX's own bsil05_a (2026-12-17): the standing flan, Valefor and Shiva are close, the flan's
jelly a little thinner. Shiva's summon differs, causes not traced: FFX draws her as clear ice while she comes down, ours
keeps her textures (without the battle look nodes, see below); an ice Shiva on the crystal is missing from ours; FFX's ice breaks her face into refracted copies, ours
only lies over it. Valefor's white flash blows out further in UE5, sky included.

Limits: where see-through layers overlap only the front one shows. Custom depth is shared, so behind another see-through
creature a creature loses its see-through pixels there (not seen yet, follows from how it works). See-through pixels cast no
shadow, and the flan's mouth, seen between its teeth, is darker than FFX's.

Both materials take FFX's battle look: `MF_FFXBattleColour` in place of `M_FFXRealizedWeapon`'s own tint (both carry
MaterialColour, so keeping both tints twice) and `MF_FFXBattleLookClassic` on the mask and opacity. Petrify turns
see-through pixels solid, where FFX's flan stays faintly see-through. Checked beside FFX in bsil05_a: Petrify Grenade on the
flan and Dingo, Threaten's sweep on the flan. The fade at the end of a death happened off screen, so it is unchecked.
In Shiva's summon the nodes hide our textured Shiva on the way down, where FFX shows only the ice one. Nothing draws the ice
one yet, so the sky is empty there. Without the nodes the textured Shiva was visible. Read from the two clips, not traced.

Shiva not streamed, in ExampleRoomMod's lit bsil05_a (2026-12-17): FFX's entrance comes through mirrored, ice Shiva on the
way down included. Two gaps that aren't streaming's: the refracted face copies are missing even mirrored (so not lost by
streaming, as first thought), and for about three seconds inside the crystal the room's hillside covers FFX's crystal.
`M_FFXRealizedWeapon` itself still takes none of it.

### The mod picks the material (2026-12-17)

Whoever lights a room picks each streamed creature's material, so nothing guesses per pixel for every creature, and
FFX's creatures aren't streamed by default: with the mirror's exposure divide they keep FFX's brightness in a lit room.
Three starting materials, in `SwapTest` for now (where they should ship is open). `M_Solid`, the default, is masked:
blended pixels below 0.9 are FFX's alpha as UE5's blue-noise dithered coverage (Dither Opacity Mask, clip 0.5), so they
keep shadows and depth. `M_SeeThrough` is the overlay of the table above, and `M_SolidUnderSeeThrough` the body under
it, which leaves those pixels to the overlay; the component needs no switch between them.

`SwapTest`, on only in bsil05_a through `BP_RoomSwaps` in its room level: the flan with see-through jelly; the Dingo
(m009), the Condor (m028), Valefor (s001) and Kimahri (c004, c104 in HD) solid alone. With ExampleRoomMod, at
DLSS 58%: feather and fur edges clean in stills, motion not judged. Seen from below against the bright sky, Valefor and
the Condor are near-black silhouettes, where FFX lights them from its camera, and in that battle camera the room's grass
stands in front of the lens. Kimahri backlit is dark too.

### Next, when something needs it

- **`MF_FFXTexture`**: FFX's live colour and alpha with the patches stamped, taken out of
  `generate_realized_weapon_material.py`, so a modder can drop it into any material. Without it blinks and flipbooks
  on the texture don't show.
- **A material per segment**, overriding `Material`. Needs a way to see segment numbers in the editor (the Source
  Library shows chr meshes there). The flan doesn't need it: its mask separates core from jelly.
- **Full mip chain** in the texture share.
- **Weapons.** The turn onto the standard grip lives in `AFFXRealizedWeapon`, so a Blueprint using only the component
  would sit wrong in the hand.
- **Party members.** Weapons and effects hang on `FFX_` points, which the streamed mesh doesn't place on a character.
- **Rigid pieces as runtime static meshes**, with box cards from `SetCardsFromBounds`; then the distance-field add-on
  and the engine's card builder.

### Not checked

- A streamed creature fading out.
- The other flans: m017-m021 share m016's UVs, so one Blueprint could claim all six. The mask was made from m016.
