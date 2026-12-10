# FFX shaders → UE5 materials

How a captured draw is matched to the FFX shader that produced it, and how that shader's material
parameters are reproduced in UE5. Everything below was established empirically; the sources are
named so claims can be re-checked rather than trusted.

## The shape of FFX's shader set

`PS3Data/Shaders/d3d11/` ships 793 compiled `.fx.phyre` files named `<main>.fx#<md5>.phyre`. They
are permutations of ~79 master `.fx` sources, and six of those cover almost all scene geometry:

| Main shader | Permutations |
|---|---|
| `PhyreDefaultLitShader` | 337 |
| `PhyreChrLitShader` | 220 |
| `PhyreWaterShader` | 74 |
| `PhyreUVAnimationShader` | 28 |
| `PhyreIceShader` | 16 |
| `PhyrePrerenderedShader` | 10 |

Each file is a Phyre cluster holding several DXBC programs (a vertex and pixel program per render
pass) plus that pass's `D3D11_BLEND_DESC` and `D3D11_RASTERIZER_DESC`. Each also names its own
switch set in plaintext next to the effect path - `ALPHA_ENABLED`, `DOUBLE_SIDED`,
`USE_CHARACTER_LIGHTING`, `SKINNING_ENABLED` and so on. The switches are compile-time defines, not
runtime uniforms: two-sidedness and alpha testing are baked into which permutation the game picks.

**The blend desc is authored nowhere on disk.** Searching all 793 files for a
`D3D11_RENDER_TARGET_BLEND_DESC` as seven 32-bit fields finds no alpha (`1,5,6,1,5,6,1`), additive
(`1,2,2,1,2,2,1`) or premultiplied (`1,2,6,1,2,6,1`) equation in *any* of them - including
`vfxadditiveshader`, which is additive by definition. The control that makes that negative mean
something is the rasterizer desc, which uses the same field width and *is* authored: every
`DOUBLE_SIDED` permutation contains only `CULL_NONE` descs, and every single-sided one contains a
`CULL_FRONT`. So a permutation's blend equation cannot be read from the shader set - it comes from
the material in the map cluster, or from the runtime. Do not go looking for it here again.

A map cluster (`map/<map>/<sub>/mdl/d3d11/<sub>.dae.phyre`) names every shader permutation it uses
by full path - `PS3Data/Shaders/PhyreDefaultLitShader.fx#<MD5>` - alongside its mesh names
(`…dae#polySurfaceShape57`), its material names (`…dae#colladafxShader19`, plus `-VertexColor`
variants) and its texture paths. Besaid 00 uses 20 DefaultLit permutations, 2 UvAnimation and 4
Water, out of the 793 shipped. The names are all in plaintext; the *links* between them are binary,
so joining mesh to material to shader needs the cluster's own class/member schema parsed.

`PEffect::m_effectFile` and `m_effectSource` are **empty at runtime** - the strings were stripped
from the shipping build (see `fahrenheit-src/src/core/clustermap.cs`). The names only exist on disk,
which is why identity is resolved offline rather than by asking the game.

## Identifying the main shader

`tools/generate_main_shader_table.py` hashes every DXBC blob in those 793 files (FNV-1a 64) and
emits `hash → (main shader, switch set)` as source. Each permutation file's compile-time switches
are serialized in plaintext between the effect path and the first DXBC blob; 41 distinct switch
names exist across all 79 mains, emitted as a `[Flags] FfxShaderSwitches : ulong`. A blob shared by
several permutations of one main keeps only the switches every containing file agrees on. Outputs:

- `src/Materials/FfxMainShaderTable.g.cs` - the mod's lookup
- `ue5-plugins/.../Public/FFXMaterials/FFXMainShader.g.h` - the matching C++ enum

2515 distinct blobs; 2482 appear under exactly one main shader and form the table. The other 33 are
shared depth/shadow programs with no single identity and are dropped.

The bytes the game hands `CreatePixelShader` are **byte-identical** to the shipped blobs - verified
by dumping 1129 runtime shaders and matching 1050 of them. The unmatched ones are 2D UI shaders,
which are not shipped under that directory. So hashing the bound shader resolves any draw, including
one never seen in a capture.

`SceneMainShaderResolver` hashes each pixel shader once at creation and caches the result; a draw
costs one `PSGetShader` and a lookup. The value travels in flags bits 3-9.

### Which switches a hash can actually resolve

**A switch is only resolvable by bytecode hash if it changes the compiled code.** One that merely
selects pipeline state leaves the blobs byte-identical, so the same blob ships in files that both
declare and do not declare it, the intersection drops it, and the bit is a permanent false.
Measured over ChrLit's 220 permutations:

| Switch | Survives intersection | Why |
|---|---|---|
| `SKINNING_ENABLED` | 1033 / 1034 blobs | rewrites the vertex program |
| `ALPHA_ENABLED` | 708 / 1177 blobs | adds the `discard` |
| `DOUBLE_SIDED` | **0 / 665 blobs** | emits nothing; it is rasterizer state |

Pairing the bound VS with the bound PS does not rescue it either - 0 of 14424 (VS,PS) pairs are
unique to a `DOUBLE_SIDED` file, against 4416 for `ALPHA_ENABLED`. Note this is a *different*
failure from `ALPHA_ENABLED` being bound only transiently: that was real signal at the wrong time,
this is no signal at all.

Measured across all 41 switches and all 79 mains, the split is not arbitrary - **switches that
select pipeline state or which passes get emitted do not survive; switches that change shading math
do**:

| Lowest survival | | Highest survival | |
|---|---|---|---|
| `POST_RENDER_PASS` | 0% | `USE_CHARACTER_LIGHTING` | 100% |
| `DOUBLE_SIDED` | 2% | `LIGHTING_ENABLED` | 100% |
| `ZPP_IGNORE_Z` | 4% | `SKINNING_ENABLED` | 100% |
| `BUILT_IN_ZPREPASS` | 4% | `CHR_TEXTURE_ANIMATION` | 100% |
| `CASTS_SHADOWS` | 7% | `SPECULAR_ENABLED` | 100% |
| `ADDITIONAL_ZPREPASS` | 8% | `MULTITEX1_ENABLED` | 96% |

Rule of thumb: if a switch describes *how* or *when* geometry is drawn, expect to read the D3D11
state object; if it describes *what colour comes out*, the table has it.

So before plumbing any new switch bit, run the intersection check with a known-good control. If it
does not survive, read the corresponding D3D11 state object at draw time instead - see
`SceneCullClassifier`. That is not a heuristic: the `.phyre`'s state desc is the authored value,
just fetched through the API rather than a table.

## What PhyreChrLitShader actually does

What the look depends on, seen in `phyrechrlitshader.fx#0f527c1b…`:

- **Light:** three directional lights and an ambient from `GlobalAmbientColor`, joined under
  `USE_CHARACTER_LIGHTING` by `CharacterAmbientLight`, `CharacterShadeColor` and `CharacterShadeCoeff`.
- **Colour:** the texture, `COLOR0` and `MaterialColour`.
- **Fog:** over view depth, set by `FogColor`, `FogNear`, `FogFar`, `FogCurve`, `FogLimit` and `fgEff`.
- **Petrify:** `GrayScaleParam`, how gray the character has turned.
- **Targets:** the colour, and the world normal in the normal g-buffer.

Notes that matter:

- **Three directional lights, half-lambert squared, no specular** in this variant. That soft,
  wrapped terminator is the FFX character look; UE's Lambert will read harsher.
- **Fog is in the material**, with a hand-tuned piecewise curve on the fog colour and a per-material
  strength (`fgEff`). FFX Room Lights applies the same fog, curve included, to UE5's own pixels through its
  post process (`PP_FFXRoomFog`, from `ue5-tools/generate_room_fog_material.py`), without `fgEff`. Its key lights
  take the walkmesh's shade through a light function (`LF_FFXRoomShade`, from
  `ue5-tools/generate_room_shade_light_function.py`).
- `ALPHA_ENABLED` variants clip alpha below `AlphaThreshold`. Variants without it never clip.
- Only three per-material knobs are read: `MaterialColour`, `fgEff`, `GrayScaleParam`
  (plus `AlphaThreshold` where present). The rest of the 1.5 KB constant buffer is `[unused]`.

## What CHR_TEXTURE_ANIMATION actually does

Decoded by diffing `phyrechrlitshader.fx#5d5942c7…` against `#479dbccf…`, which differ by exactly
this switch (57 such pairs exist). The switch takes the shader from **1 texture / 51 instructions**
to **7 textures / 120 instructions**. It is neither UV-scrolling of the base texture nor a plain
second-texture composite - both earlier guesses were wrong. It is a **6-layer UV-rect decal system**.

The layers go over the base texture in order. Each maps the base UV into its own rectangle, samples its
texture there, tinted by `COLOR0`, and blends it over what lies below by its weight. Outside the rectangle,
less a margin of 0.001, it does nothing.

Bindings are `TextureSampler` (base, t0) plus `AnimSampler`..`AnimSampler6` (t1-t6), each with its
own sampler state. Per layer: `AnimTranslate_GAMEn` / `AnimScale_GAMEn` define a rectangle in base
UV space, and `layerN` is the blend weight.

So a layer is a **patch stamped onto a rectangle of the base UV**: the translate/scale say *where*,
`layerN` says *how strongly*. This is what the game's `*_anim` textures are - eye blinks are a small
patch over the eye region with `layerN` driven 0→1, not a full-face variant. The constants'
offsets are permutation-specific, as always, and must come from reflection.

## Piping material parameters

Parameter offsets **differ per permutation** - `MaterialColour` sits at byte 1344 in a 3-switch
ChrLit variant and 6464 in a 7-switch one. `DxbcConstantBuffer` therefore reads each shader's own
`RDEF` reflection chunk to find the offset, cached per shader at creation
(`SceneMaterialParameters`).

At draw time `SceneMaterialColourCapture` copies the values out of the bound cb0 with
`CopySubresourceRegion` - GPU-to-GPU, because reading a constant buffer on the CPU needs a staging
copy and a `Map`, which stalls the render thread.

**Constant-buffer copies must be whole 16-byte blocks.** A 4-byte copy is silently dropped - this
cost hours. `AlphaThreshold` is therefore fetched by aligning its offset down to a 16-byte boundary
and sending which component to read (flags bits 11-12).

Capture is per draw: every published draw copies its own MaterialColour and scalar block into its
own slot. Two earlier designs deduplicated the copy per (texture, blend, main[, alpha bits]); both
failed the same way, because **texture id is not material identity**. FFX materials sharing a
texture atlas can differ only in their cb0 values - Yuna's staff shares her atlas but carries a
nonzero `AlphaThreshold` where her body pieces carry 0 - and the game toggles blending per character
over time (fade-ins observed flipping whole characters Opaque → blended and back within seconds).
Any per-frame collapse therefore hands one member's values to the whole group, which is what flipped
the staff translucent and the flan opaque. The UE side groups sections by (texture, main, blend,
two-sided, quantized threshold value) instead - stable, because thresholds and cull mode are
authored constants. Copies are per frame, not persistent - the values animate (`MaterialColour` was observed
moving 0.954 → 0.969 → 0.979 during a fade-in).

Publish order differs from capture order when draws are filtered, so each published draw's slot
index is uploaded in its own buffer rather than assumed to line up.

### Wire format

Row 0 of the shared texture: texel 0 is the header, then **three texels per draw**.

```
texel 0   [vertexCount, strideBytes, frameSerial, drawCount]
texel A   [firstVertex, vertexCount, textureId, flags]
texel B   MaterialColour (rgba)
texel C   scalars; .x = AlphaThreshold
```

`flags`: bits 0-1 blend mode, bit 2 has vertex colour, bits 3-9 main shader, bit 10 declares an
alpha threshold, bits 11-12 which component holds it, bit 13 pass has alpha blending, bit 15
two-sided. **Bit 14 is retired** - it carried `ALPHA_ENABLED`, and reusing it would let a stale mod
paired with a fresh plugin read as two-sided. The word round-trips through a `float`, so bit 23 is
the real ceiling, not bit 31.

`TexelsPerDraw` is duplicated in three places - `SceneGeometrySharedBuffer.cs`,
`SceneGeometryPack.hlsl`, `FFXSceneGeometryStream.cpp`. They must agree. A mismatch does not error;
it writes one draw's colour over another draw's vertex range, and the symptom is invisible geometry
and characters rendering saturated red. **Consider generating these constants** the way the shader
enum is generated.

The vertex layout is duplicated across **four** places, not three: `TexelsPerVertex` in those same
files plus `kExpectedStride` (32) in `FFXSceneFrameParser.cpp`, which the plugin checks the header
against. That one does error, loudly - `Rejected header: stride=N (expected M)` every frame, with no
geometry and no camera, since the camera rides in the frame that gets rejected. It is the first thing
to grep for after any vertex-format change.

## What PhyreDefaultLitShader actually does

What the look depends on, seen in `phyredefaultlitshader.fx#17e14d70…` (`DOUBLE_SIDED`, `RECEIVE_SHADOWS`,
`TEXTURE_ENABLED`, `VERTEX_COLOR_ENABLED`; its sibling in the same file only lacks the clip):

- **Albedo:** the texture, `MaterialColour` and `COLOR0`, alpha included, clipped by `AlphaThreshold`.
- **Emissive:** `MaterialEmissiveness`, brightening the colour.
- **Fog:** the same inputs as ChrLit's.
- **Brightness:** `clrScaleFactor`, for colour and alpha, and a tone curve on the colour.
- **Targets:** the colour, and the world normal.

**DefaultLit has no lighting.** No `dot(N,L)`, no light loop, no `GlobalAmbientColor` read - the
register is declared and unused. Terrain's lighting is baked entirely into `COLOR0`. That is the
fundamental difference from ChrLit's three half-lambert lights, and it shows in the switch
frequencies: `VERTEX_COLOR_ENABLED` on 165 of 337 permutations, `SPECULAR_ENABLED` on exactly 1 and
`NORMAL_MAPPING_ENABLED` on 4.

Differences from ChrLit worth noting: the clip tests **raw texture alpha** before the
`MaterialColour`/`COLOR0` multiplies (ChrLit's material masks on the multiplied alpha - one of the
two is wrong and ChrLit has not been re-checked); `FogColor` is not tone-curved on the way in, the
curve is applied to the final result instead; and the normal target's
alpha is 1.0 where ChrLit writes 0.5.

Every one of the 337 DefaultLit permutations has a **unique** switch set, so there is no "typical"
one to model on. `MaterialColour` sits at 1008 and `AlphaThreshold` at 1068 (block 66, component 3),
both handled by the existing reflection lookup with no wire change. `MaterialEmissiveness` (1040)
and `clrScaleFactor` (848) are read by the shader but not captured; both default to identity.

## What PhyreWaterShader actually is

Census of all 74 permutation files (same plaintext-switch parse the table generator uses): every
one declares `NORMAL_MAPPING_ENABLED` + `NORMAL_MAPPING2_ENABLED` + `SPECULAR_ENABLED` +
`RECEIVE_SHADOWS`; then `CUBEMAP_ENABLED` 70/74, `ALPHA_ENABLED` 70, `MULTITEX1_ENABLED` 68,
`TEXTURE_ENABLED` 68, `VERTEX_COLOR_ENABLED` 37, `MASK_DEPTH` 32, `REFRACTION_ENABLED` 30,
`DOUBLE_SIDED` 22, fog/projective-shadow variants below that.

From the RDEF of `phyrewatershader.fx#0fd71cb4…` (refraction + depth mask + the works):

- The PS binds `ColorBuffer` at **t0** (a scene-colour grab) and `DepthStencilBuffer` at t1;
  the material texture `TextureSampler` sits at **t2**, then `TextureSampler1`,
  `NormalMapSampler`, `NormalMap2Sampler`, `CubeMapSampler`. **Slot 0 is not material identity
  for water.** Six of the 74 have no `TextureSampler` at all - refraction-only surfaces with no
  material texture.
- cb0 declares `MaterialColour` (1008) and `AlphaThreshold` (476) under the standard names, so
  the existing reflection capture resolves both unchanged. Water-specific authored constants sit
  alongside: eight `ScrollSpeed_{tex0,tex1,nml1,nml2}_{X,Y}` rates (consumed by the VS - scrolling
  happens in the vertex stage), `MultiTexBlendFactor`, `SpecularColor`, `SpecularShininess`.
  None of those are captured yet; they are the obvious candidates if panner speed/spec should
  ever come from FFX's own values.

So FFX water is: base texture (+ optional second texture) + two scrolling normal maps + specular
+ static cubemap reflection + optional scene-colour refraction + optional depth-masked soft
edges. That is exactly UE5's Single Layer Water feature list, so the shader math is not ported -
the engine equivalent replaces it wholesale.

### How water renders in UE5

`M_Water` (`/Game/Materials/Vanilla/M_Water`) is a **MaterialInstanceConstant of the Water
plugin's `Water_Material_CustomMesh`** applied to the captured water mesh - no water actors
required. The vanilla lookup loads any `UMaterialInterface`, so the instance at the path *is*
the routing switch; look tuning happens on the instance's exposed parameters. With no
zone/body feeding it, the material renders its "Default Distant Water" fallback layers
(parameters literally named `Default Distant/Near Water ...`), which reads as far-ocean shading
up close - accepted for now.

A **WaterZone + WaterBodyOcean prototype** was built and parked (2026-08-10). Findings, for
whenever it is revived:

- It works: real Gerstner waves, far mesh to the horizon, and the captured water can be
  suppressed with zero code by pointing the M_Water instance at the plugin's `InvisibleWater`
  debug material.
- A `WaterBodyOcean` always carves an island cutout around its spline - park it under the
  landmass. The zone's water tiles cull wherever ground sits above the water surface: the
  level's flat Landscape at Z=100 punched ring-shaped holes until it was moved (that Landscape
  has since been deleted from the level entirely).
- **The blocker: wave attenuation.** Epic damps waves by water depth over ground registered
  with the WaterZone; with nothing registered, full-height open-ocean swell rolls through the
  beach. Reviving the ocean means either registering captured terrain as zone ground actors
  (unproven for procedural meshes) or authoring a calm wave spectrum and accepting no
  shore damping. **Nothing captured from
FFX feeds it**: the mirrored base texture arrives with FFX's UV scroll baked into TEXCOORD0 and
crawls at the game's authored rate, which reads as broken next to modern water, so FFX texture,
vertex colour and MaterialColour were all deliberately dropped (the runtime still sets those MID
parameters; they no-op against Epic's parameter names).

A hand-built SLW material was tried first and **never transmitted scene colour on any mesh** -
opaque water however the coefficients were set. The full elimination run is recorded here so it
is never repeated: coefficients zeroed (no change), `ColorScaleBehindWater` explicitly wired to
1 (no change), shading model bounced through the property-edit path (no change), flat normal (no
change - became a pure mirror), every material output pin audited clean (no stray
Metallic/Emissive wire), all `r.Water.SingleLayer*` cvars at healthy defaults, deferred shading
confirmed. The decisive probe: an isolated engine plane over the Landscape with a white cube
beneath it - Epic's `Water_Material_CustomMesh` showed the cube through the surface immediately
on the same plane in the same level; the hand-built material never did. Root cause inside the
hand-built asset was not identified; it was deleted rather than debugged further. **When a
from-scratch material misbehaves inexplicably, A/B against the engine's own material of that
class on an isolated mesh first** - it partitions material-vs-environment in one step.

The ripple textures are the Water plugin's own tiling normals
(`/Water/Textures/Normals/T_Water_TilingNormal_Waves_02` and
`_With_Height_02_Softened`) referenced directly - the plugin content dependency is accepted
deliberately, since its extras (underwater post-process, caustics) may be used later. The Water
*plugin's actors* (WaterBody, splines, Landscape terraforming) are not used: they author water
into a world UE owns, and this world arrives per-frame from the game. SLW's
refraction, absorption and depth fade read scene depth/colour of whatever sits beneath - the
captured geometry writes both, the same inputs the native shader binds via
`ColorBuffer`/`DepthStencilBuffer`, so shoreline behaviour needs no terrain upgrade to work.

Because SLW is an opaque, depth-writing pass, `IsTranslucentGroup` returns false for Water
groups regardless of captured blend state - water never enters the translucent path (no
dedicated component, no centroid sorting) and the variant lookup lands on `M_Water` Base.

That one line is the entire water feature on the code side. Water needs no capture-side work at
all: the main-shader hash already names it, and `M_Water` reads nothing FFX sends.

## How FFX blends terrain

Measured from a Besaid group dump (71 groups), not inferred. There is no layer system, no splat map
and no second texture: DefaultLit samples one texture. FFX lays a **second thin skin over the
ground**, sampling the *same atlas* so it can pick up the neighbouring terrain's texels, and
cross-fades it in with **per-vertex alpha**.

The dump splits into three populations:

| population | n | what it is |
|---|---|---|
| `opaque`, threshold 0 | 38 | base geometry |
| `alphaTested`, threshold 0.5 | 11 | real cutouts - foliage cards |
| `alphaTested`, threshold 0, translucent | 22 | the blend layer |

18 of the 22 share their texture with an opaque group, and 19 are ground-hugging: Y extent 2-10% of
their footprint (one is 0.52 tall over a 9.8 span). **20 of the 22 carry a 0.000 - 1.000 vertex-alpha
ramp**; the two that read flat 1.0 are the vertical ones, standing objects rather than seam skins.

Vertex alpha measures 0..1 globally, so scene `COLOR0.a` does **not** use the PS2 `0x80 = 1.0`
convention the vfx tint does. It would need no scaling on the wire - but it is not on the wire:
capture drops it (`ColorComponents = 3`) and the assembler substitutes 1.0, so every skin arrives
fully opaque. That is why the skins render as solid squares standing off the ground. They always sat
slightly above the terrain - that is how the trick avoids z-fighting - and in FFX their edges fade to
nothing, so no edge is ever visible. At opacity 1 you see the sheet.

Note FFX has **no lighting pass** - DefaultLit has no `dot(N,L)`, lighting is baked into `COLOR0.rgb`
- so blending after lighting and before it are the same operation there. Under UE5's deferred
renderer they are not. The pre-lighting analogue is a mesh decal, where the skin's albedo mixes into
the g-buffer and one lighting pass covers the result; translucency gets the edges right and the
lighting wrong (skin lit separately, no depth write, per-primitive sorting). **Both were tried and
neither shipped** - see the two sections below before reaching for either again.

### The sheet draw state, measured (2026-08-17)

Read off the live `D3D11_DEPTH_STENCIL_DESC` / `D3D11_BLEND_DESC` / `D3D11_RASTERIZER_DESC` by
`SceneStateProbe` (`FfxUe5.SceneCaptureModule.log`), not inferred. Every one of Besaid's 25
classified sheets reported the same state:

```
DefaultLit depth(test=True write=True func=LESS_EQUAL)
           blend(SRC_ALPHA/INV_SRC_ALPHA op=ADD mask=0xF)
           bias(0 slope=0 clamp=0 cull=CULL_FRONT)
```

Three things follow:

- **Sheets write depth.** They are genuine depth-writing surfaces to FFX, not overlays. In the same
  log `Vfxadditive` and unnamed effect blobs come back `write=False`, so the absent depth write
  really is what separates effects from ordinary scene translucency.
- **Depth bias is 0 on every state object in the scene.** The "sits slightly above the ground"
  offset is baked into vertex positions, so it survives capture. Nothing needs re-deriving.
- The blend equation is a plain `SRC_ALPHA/INV_SRC_ALPHA` over. Consistent with the blend desc not
  being authored on disk (above) - it comes from the runtime state object.

The pixel shader agrees: alpha is the product of the texture's, `MaterialColour`'s, `COLOR0`'s and
`clrScaleFactor`'s. **`clrScaleFactor` is not captured.** DefaultLit also writes MRT1 = `normalize(TEXCOORD6)`, a world normal.

### Dead end (2026-08-17): terrain sheets as mesh decals

Rendering sheets as mesh decals was built twice - whole sheets, then margins only - and abandoned.

Mechanically the decal works: the classifier (`IsTerrainBlendSkin`, `FFXStaticMeshSet.cpp`) is
static path, DefaultLit, translucent-routed, any vertex alpha <= 0.001, and it cleanly split
Besaid's 26 transparent segments into 20 skins + 6 standing objects. `M_DefaultLit_Decal`
(Deferred Decal domain) stamps correctly in an editor rig.

**Why it cannot work**: a mesh decal rasterizes its own mesh (`MeshDecals.usf` transforms it
through `TranslatedWorldToClip` plus a small `DecalDepthBias`), but in the g-buffer path it is then
stencil-tested for equality against the `RECEIVE_DECAL` bit -
`GetMeshDecalDepthStencilState`, `PostProcessMeshDecals.cpp:39`. Only opaque and masked base-pass
geometry sets that bit. Over empty space the test fails and the fragment is discarded before it
writes anything, so a decal can never *create* a pixel - only modify one. Any sheet area with
nothing behind it renders as a hole. Symptom seen in-scene as missing terrain.

The follow-on plan - split each sheet by vertex alpha into masked interiors plus decal margins -
**was designed but never implemented, and the measurement that would have justified it came back
against it.** Counting triangles whose three corners all read alpha >= 0.999 over 25 sheets gave
**83 interior vs 577 margin**, with **11 sheets at zero interior** and none interior-majority.
Caveat on that metric: several sheets are only 4-60 triangles, and on a mesh that coarse nearly
every triangle touches a ramped edge, so it is a lower bound on opaque area rather than a measure
of it. Redo as a per-vertex alpha histogram before trusting it either way.

A dithered-mask crossfade was considered and rejected: its result depends on the temporal-AA
resolve, and the project's AA direction is DLAA.

### Why no draw-time approach works, and what ships instead

Decals, translucency, the interior/margin split and RVT ground blending were all tried. They fail
for one shared reason: **no UE5 primitive both writes depth and blends its colour with what is
behind it.** The base pass does not blend; decals blend but write no depth and are stencil-gated to
pixels other geometry wrote; translucency blends but never writes scene depth
(`AllowTranslucentCustomDepthWrites` is *custom* depth). Exact mimicry is only available by
replaying FFX's baked `COLOR0` unlit, which the project rejected in favour of UE5 lighting.

RVT ground blending was additionally rejected because it is a top-down world-space projection and
the scene contains near-vertical blend skins.

**Shipping state**: sheets render as **plain opaque geometry**. Nothing classifies them any more -
there is no sheet-specific code in the plugin, and `EVanillaVariant::Decal` was removed. They come
out opaque because `COLOR0.a` never leaves the mod: `ColorComponents = 3` and the canonical vertex
is back to 32 bytes, so the ramp that would fade their edges is not captured. Result: no holes,
correct heights, hard colour seams where sheets overlap. That was accepted as good enough.

The blend is expected to become moot rather than solved: the destination is mesh terrain painted by
hand, keeping FFX's shape. Since the crossfade is output-merger blending - colour only, vertex
positions untouched - the shape is fully recoverable and repainting deletes the problem. The real
task there is merging sheets into one non-overlapping paintable surface with usable UVs, offline.

### M_DefaultLit translucency: broken that day, cause unresolved (2026-08-17)

Translucent instances of `M_DefaultLit` rendered **opaque** with the product chain on
`MP_Opacity` and **invisible** with a literal Constant at 0.3, 0.7 and 1.0 alike - measured by
pixel sampling on isolated editor planes - while identical setups on `M_ChrLit` worked (all 128
material properties diff identical, graphs semantically identical). Two candidate causes, both
unproven: damaged `.uasset` input state, or stale compiled shader permutations that survive
`recompile` calls and instance reparenting within a session. A later "it's translucent now"
sighting turned out to be the ChrLit-parented bridge instance, not evidence either way. The
arbiter, whenever it matters again: a translucent instance parented **directly** to
`M_DefaultLit` (e.g. the green `MIC_OpacityTestDirect` test plane) in a fresh editor session. If
it transmits, blame stale shaders; if not, rebuild `M_DefaultLit` fresh - fresh builds wire
opacity fine (the decal master proved that).

Meanwhile `MI_DefaultLit_Translucent` is a **duplicate of `MI_ChrLit_Translucent`, parent
`M_ChrLit`** - same `tex x VC x MC` colour and alpha math, anim layers idle at 0 - so everything
resolving the translucent DefaultLit variant works regardless.

## Two-sidedness

FFX **culls front faces, never back**. Across a full scene capture the only cull modes observed were
`CULL_FRONT` (single-sided) and `CULL_NONE` (two-sided); `CULL_BACK` never appears, and
`FrontCounterClockwise` is always false. Since UE culls back faces, something in the capture path
must already invert winding - plausibly the mirroring in the transform bake, which flips triangle
order as a side effect. Worth knowing: "single-sided" in FFX and in UE show *opposite* faces unless
that flip holds.

Observed per main:

| main | cull modes | material authored? |
|---|---|---|
| DefaultLit | FRONT and NONE | yes |
| ChrLit, Water, UvAnimation | FRONT | ChrLit only |
| Prerendered, Vfxadditive, Vfxdttspecial, Unknown | NONE | no |

The four NONE-only mains have no authored material, so they fall through to `M_FFXBase`, which sits
outside the variant lookup and is hardcoded single-sided. They cannot render two-sided at all today.

## UE5 side

One material per main shader, named after it, under `/Game/Materials/Vanilla/M_<Main>`.
`FindVanillaMaterial` loads it lazily and caches misses, so mains without an authored material fall
back to the blend-mode material and can be filled in one at a time.

**Caching misses means a material authored while the editor is running is never picked up** - the
null is cached for the session, so restart PIE after *creating* a variant. Editing an existing
material or instance needs no restart: a MID is a child of its parent asset, so graph edits and
`BasePropertyOverrides` changes propagate live. Only the miss cache is stale, not the materials.

Blend mode and two-sidedness are *static* material properties in UE; a runtime MID cannot change
either, so each combination is its own authored instance. `EVanillaVariant` selects between them:

```
M_<Main>                          Masked,      1-sided
MI_<Main>_TwoSided                Masked,      2-sided
MI_<Main>_Translucent             Translucent, 1-sided   (TranslucentOpacity = 1)
MI_<Main>_Translucent_TwoSided    Translucent, 2-sided   (child of _Translucent)
```

There was briefly a fifth variant, `M_<Main>_Decal` (Deferred Decal domain, a master because domain
is not instance-overridable), serving the terrain blend skins. **`EVanillaVariant::Decal` was removed
on 2026-08-17** when the decal approach was abandoned - see "Dead end: terrain sheets as mesh
decals". The `M_DefaultLit_Decal` asset is still on disk but nothing in the plugin references it.

Two-sidedness comes from `BasePropertyOverrides.bOverride_TwoSided` + `twoSided`, the same mechanism
`MI_<Main>_Translucent` uses for `bOverride_BlendMode`. A MID created from one of these inherits the
override through its parent chain. Both ChrLit and DefaultLit have the full four-variant matrix.

`M_ChrLit` currently:

```
BaseColor    = texture.rgb × VertexColor × MaterialColour.rgb
alpha        = texture.a × MaterialColour.a
OpacityMask  = lerp(alpha − AlphaThreshold + 0.5, alpha, TranslucentOpacity)
               BlendMode = Masked, OpacityMaskClipValue = 0.5, no dithering
Roughness    = 0.85          (no FFX counterpart - authored, not ported)
```

The mask is a **deterministic clip**: a pixel exists iff `alpha >= AlphaThreshold` - exactly FFX's
discard, nothing more. Thresholds are plain 0..1 values; 0 means "never clips" by construction
(`alpha + 0.5` always meets the 0.5 clip), so non-cutout surfaces need no sentinel. Edge softening
is an anti-aliasing/post concern, deliberately not baked into the material. `DitherTemporalAA` was
tried at length to emulate FFX's blend-of-survivors and abandoned: it passes pixels in *proportion*
to its input, so some fraction of fully transparent texels always leaks through, and every
reformulation traded one artifact for another. `MI_ChrLit_Translucent` overrides
`TranslucentOpacity` to 1, routing plain `alpha` to the mask input.

**`MP_Opacity` and `MP_OpacityMask` are separate properties** and an instance overriding `BlendMode`
to Translucent does *not* reroute one into the other. A translucent material reads `MP_Opacity`;
`MP_OpacityMask` is ignored there. Leaving `MP_Opacity` unconnected defaults it to 1.0 and the
surface renders fully opaque - it looks like translucency is broken when in fact the pin was never
wired. Both `M_ChrLit` and `M_DefaultLit` connect `MP_Opacity` to
`texture.a × MaterialColour.a [× VertexColor.a]` for this reason.

`M_DefaultLit` mirrors it, with the clip on **raw** texture alpha as FFX has it:

```
BaseColor    = texture.rgb × MaterialColour.rgb × VertexColor.rgb
OpacityMask  = lerp(texture.a − AlphaThreshold + 0.5,
                    texture.a × MaterialColour.a × VertexColor.a,
                    TranslucentOpacity)
Roughness    = 0.85
```

Both use the same parameter names - `baseColorTexture`, `MaterialColour`, `AlphaThreshold`,
`TranslucentOpacity`, `roughness` - so the component binds them without per-material C++. Neither
carries FFX's fog: FFX Room Lights' post process fogs every UE5 pixel, these included. Tonemapping is UE5's.

`COLOR0` is kept deliberately. It carries FFX's baked lighting, so terrain is lit twice under the
UE5 rig, but it darkens an otherwise blown-out scene and that is the preferred trade for now.

Two rules decide how a surface is drawn, both driven by the **captured cb0 values**. The
`ALPHA_ENABLED` switch was tried as the cutout marker and is the wrong signal: FFX binds those
permutations only transiently (fades - every `AlphaEnabled` line in the runtime switch logs has
`blending=True`), so keying on it marks nothing as cutout in steady state and every character
renders solid. The authored threshold *value* is present in cb0 regardless of permutation, and it
is the real ground truth.

Three independent facts decide it, and no two of them are enough. `IsTranslucentGroup` is the single
place it is computed, used for both the material and the mesh routing so they cannot disagree:

| blending | discard | threshold | result |
|---|---|---|---|
| no | - | - | opaque |
| yes | yes | > 0 | masked, at FFX's own threshold |
| yes | yes | 0 | translucent - the discard is compiled but **inert** |
| yes | no | - | translucent |

The inert-discard row is the subtle one: FFX ships permutations containing a `discard` whose
threshold is 0, where `alpha - 0 < 0` never holds. Reading the discard alone marks those masked and
they render as hard cutouts - this is what made the flan's body opaque. Reading the threshold alone
(the old `threshold <= 0` test) misses shaders with no discard at all. `DefaultAlphaThreshold` used
to paper over the gap and has been **removed**: a clipping pass now always carries FFX's real value,
and a pass at threshold 0 goes translucent instead of needing an invented cutoff.

Hair uses `DitherTemporalAA` rather than translucency deliberately: masked blend writes depth, so
sorting stays correct, and TAA resolves the dither into a soft edge. It requires TAA/TSR to be on.

## Known gaps

- **Fades pop instead of dissolving.** Runtime blending is ignored for material selection, so a
  fading character stays opaque until it stops being drawn. Reproducing fades needs
  `MaterialColour.a` driven opacity, not a blend-mode change.

- **`CHR_TEXTURE_ANIMATION` is being implemented.** Decoded above; `SceneMaterialProbe` historically
  read SRV slot 0 only and sent one texture id, dropping t1-t6. Visible on the flan, whose animated
  interior renders wrong while its main surface is correct, and on every blinking character.
- **Capture requires world position at `TEXCOORD1.xyz`.** Shaders exporting only `SV_POSITION` are
  dropped. Most are depth/shadow passes that *should* be dropped, but a handful write colour and are
  lost. A clip-space fallback that unprojects with the camera matrices was built and works (it fixed
  Yuna's staff), but was removed as dead code: shader signatures alone cannot separate 3D geometry
  from 2D UI, and capturing UI as scene geometry produces artifacts. It had an
  input-signature parser, a clip-w-in-colour-slot layout, flag bit 14 and a UE-side
  unproject. Reviving it needs a discriminator that isn't signature sniffing - render target, depth
  state, or IA vertex stride all showed a clean split in the identity capture (scene draws
  `stride=12`, UI `8`/`16`).
- **Translucent self-sorting.** Only shows when one translucent object overlaps itself. Transforms
  are baked into the vertices with the actor at identity, so every section shares a bounds origin and
  UE has nothing to sort by. This is the standing explanation for the summon's depth problems, and
  it is why **the 0.333 masked fallback is being kept deliberately** rather than replaced by a
  better blend signal: masked writes depth and sorts correctly, translucent does not. Routing more
  surfaces to translucent makes the sorting worse, and is what produced the earlier state where hair
  was translucent but still visible where it should not have been.

  **Resolved 2026-08-09** by fixing both halves. UE sorts translucency **per primitive, never per
  section**, so the two failures needed different fixes:

  - *Objects against each other* - every section lived in one `UProceduralMeshComponent`, sharing
    one bounds. Translucent groups now get a dedicated component each
    (`FindOrCreateDedicatedMesh`), so UE has distinct primitives to sort. They cannot be merged into
    one section instead: a section carries one material and each group has its own texture.
  - *An object against itself* - nothing sorts triangles inside a section, so a surface crossing
    itself drew in buffer order. `BuildSection` now emits translucent sections **back-to-front** by
    centroid distance. Indices are rebuilt every frame for animated geometry anyway, so this is
    close to free. Note it re-sorts on section rebuild, not on camera movement: a *static*
    translucent object will not re-sort as the camera orbits it.

  Dead ends recorded so they are not re-chased: two-sided translucency, `MI_DefaultLit_Translucent`,
  the `MP_Opacity` connection, camera/render-target mismatch (a probe logged zero occurrences), and
  the world-map handedness - flipping `PositionScale` to +10 with explicitly reversed winding
  changed nothing and was reverted.

  Candidate causes investigated and **ruled out** first, recorded so they are not re-chased:
  - *Two-sidedness writing back-face depth* - the depth issues predate the two-sided work.
  - *`MI_DefaultLit_Translucent` routing terrain into the translucent pass* - real, but terrain was
    not the affected geometry.
  - *`MP_Opacity` newly connected on `M_DefaultLit`* - translucency skips the depth write whatever
    the opacity value is, so connecting the pin changed appearance, not sorting.
  - *Camera taken from the wrong view* - the camera cb0 comes from the first draw of the frame while
    geometry is filtered to the dominant render target, so in principle the two could disagree. A
    probe found **zero** mismatches across a full session; first-draw was always the dominant target.
    A fix keying cameras by render target was written and then reverted as speculative - the
    ambiguity does not occur in practice. Re-add it only if a probe ever shows otherwise.

  Standing rule: **do not route self-overlapping geometry to translucent.** UE does not sort within
  a section, so anything that can overlap itself - characters, hair, summons - must stay masked.
  This is the same conclusion the 0.333 fallback rests on.
- **The base-texture SRV slot is hardcoded to 0 and is wrong for some mains.** `SceneMaterialProbe`
  always probes t0, but `TextureSampler`'s bind point varies. Census over every unique pixel program
  in the 793 shipped shaders:

  | main | `TextureSampler` at |
  |---|---|
  | ChrLit (1440 blobs), DefaultLit (74), UvAnimation, Prerendered | t0 only |
  | Water | t0 ×6, **t2 ×8, t4 ×2** |
  | Ice | t0 ×3, **t2 ×5** |
  | `vfxadditive`, `vfxadditivenclip`, `vfxdefault`, `vfxdttspecial`, `vfxextendedalphamodulate`, `vfxshape` | **t1 only** |

  So Ice and the vfx families are being handed whatever sits at t0 instead of their base texture,
  and it went unnoticed because the two mains carrying most of the visible scene are t0. Water is
  affected too but does not care - `M_Water` reads no FFX texture - though probing t0 on a
  refraction permutation does clone the scene-colour render target into a shared texture and bind
  it as albedo, one full-screen clone plus a copy every 60 frames for nothing.

  A fix was written and reverted as out of scope: read the bind point from each shader's RDEF
  resource-binding table (32-byte entries, name at +0, `D3D_SIT_TEXTURE` = 2 at +4, bind point at
  +20) alongside the existing cbuffer-variable lookup, and pass it to `ResolveTextureId`, which
  already takes a slot. Worth doing when Ice or the vfx mains get an authored material - not before,
  since nothing consumes their textures today.

- **The summon cutscene→battle transition breaks.** Reproduced on upstream Fahrenheit `main` with
  an empty `loadorder`, so it is neither this mod nor the fork.
- **UvAnimation and Prerendered have no authored material** and fall through to `M_FFXBase`,
  losing `MaterialColour`, the alpha threshold and two-sidedness together. Prerendered draws
  entirely with `CULL_NONE`, so all of it is wrongly single-sided today. Water graduated to
  `M_Water` on 2026-08-09.
- **`FfxShaderSwitches` is currently unread by the mod** - nothing consumes a switch bit since
  `DOUBLE_SIDED` moved to the rasterizer state, so the enum and the parallel `Switches[]` array
  (2482 entries, ~20 KB of the DLL) are idle. **Keep them anyway:** `CHR_TEXTURE_ANIMATION` survives
  the intersection at 814/815 and `MULTITEX1_ENABLED` at 26/27, so the next step consumes this table
  directly.

## How the anim layers are wired

Capture reads `AnimSampler`..`AnimSampler6` from SRV slots 1-6 and copies the cb0 block in one
`CopySubresourceRegion`. `SceneMaterialParameters` finds it by reflection and **verifies `layer1`
sits at the expected +100** before accepting it, so a permutation laying them out differently is
skipped rather than read as garbage.

Layers do not inflate every draw - most have none. Instead **flags bits 16-23 hold an anim slot
index** (0 = none) into a 255-entry table carved from row 0 after the draw table, so `TexelsPerDraw`
stays 3 and existing geometry is untouched. `MaxDraws` came down from 5456 to 4096 to make room.
Per slot: two CPU-written texels of layer texture ids, then eight the pack shader fills from the
captured cb0 block. `AnimTableTexel` travels in the params cbuffer rather than being duplicated into
the HLSL.

## Rebuilding

```powershell
.\fahrenheit-src\build.ps1                       # core → fahrenheit/bin
.\fahrenheit\mods\ffx-ue5\build.ps1              # mod  → fahrenheit/mods/ffx-ue5/bin; launch_fh.bat copies it out
# then the harness's start_ffx and start_ue5 deploy the mod and the plugin (AGENTS.md)
```

The mod DLL is ~105 KB with the main-shader table and ~70 KB without it, which is a quick way to
tell whether the tree you built has this work in it.

Two gotchas that cost real debugging time:

- **The mod builds into its `bin`, not the DLL FFX loads** - launch_fh.bat (or the harness's start_ffx) copies it
  out, and fails if FFX still has the loaded copy locked. Check the build actually reported `Build succeeded`.
- **Deploying the plugin is a separate step from editing it.** Editing `ue5-plugins/FFXBridge` does
  nothing until start_ue5 deploys it to the UE project and compiles it there. Verify with
  `diff -rq` on the two `Source/` trees before concluding a feature does not work; on 2026-08-09
  the two-sided path was debugged against a plugin binary that predated the change entirely.
