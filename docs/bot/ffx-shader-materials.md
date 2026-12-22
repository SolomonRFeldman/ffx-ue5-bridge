# FFX's scene shaders

How a captured draw is matched to the FFX shader that produced it, and what those shaders do. Everything
below was established empirically; the sources are named so claims can be re-checked rather than trusted.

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

`ffx/tools/generate_main_shader_table.py` hashes every DXBC blob in those 793 files (FNV-1a 64) and
emits `hash → (main shader, switch set)` as source. Each permutation file's compile-time switches
are serialized in plaintext between the effect path and the first DXBC blob; 41 distinct switch
names exist across all 79 mains, emitted as a `[Flags] FfxShaderSwitches : ulong`. A blob shared by
several permutations of one main keeps only the switches every containing file agrees on. Outputs:

- `ffx/src/Materials/FfxMainShaderTable.g.cs` - the mod's lookup
- `ue5/Source/FFXBridge/Public/FFXMaterials/FFXMainShader.g.h` - the matching C++ enum

2515 distinct blobs; 2482 appear under exactly one main shader and form the table. The other 33 are
shared depth/shadow programs with no single identity and are dropped.

The bytes the game hands `CreatePixelShader` are **byte-identical** to the shipped blobs - verified
by dumping 1129 runtime shaders and matching 1050 of them. The unmatched ones are 2D UI shaders,
which are not shipped under that directory. So hashing the bound shader resolves any draw, including
one never seen in a capture.

`MainShaderResolver` looks each pixel shader up by its hash.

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
does not survive, read the corresponding D3D11 state object at draw time instead. That is not a heuristic:
the `.phyre`'s state desc is the authored value, just fetched through the API rather than a table.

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
  post process (`PP_FFXRoomFog`, from `ue5-tools/content/generate_room_fog_material.py`), without `fgEff`. Its key lights
  take the walkmesh's shade through a light function (`LF_FFXRoomShade`, from
  `ue5-tools/content/generate_room_shade_light_function.py`).
- `ALPHA_ENABLED` variants clip alpha below `AlphaThreshold`. Variants without it never clip in the shader, but
  FFX draws solid segments with holes (the lattice on Tidus's shorts, c001 segment 7; many of Yuna's) with those variants,
  blending off and alpha to coverage on. `AlphaThreshold` is set for them all the same (0.5 and 0.35 there), though
  reflection marks it unused.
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

## Material parameters

Parameter offsets **differ per permutation** - `MaterialColour` sits at byte 1344 in a 3-switch
ChrLit variant and 6464 in a 7-switch one. `DxbcConstantBuffer` therefore reads each shader's own
`RDEF` reflection chunk to find the offset, cached per shader at creation
(`SceneMaterialParameters`).

**Texture id is not material identity.** FFX materials sharing a texture atlas can differ only in their
cb0 values - Yuna's staff shares her atlas but carries a nonzero `AlphaThreshold` where her body pieces
carry 0 - and the game toggles blending per character over time (fade-ins flip whole characters
Opaque → blended and back within seconds). The values also animate: `MaterialColour` was observed moving
0.954 → 0.969 → 0.979 during a fade-in.

**A `discard` can be inert.** FFX ships permutations with a `discard` whose threshold is 0, where
`alpha - 0 < 0` never holds, so a blended pass is a cutout only when it has the discard and its threshold
is above 0. The `ALPHA_ENABLED` permutations are bound only during fades.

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
`MaterialColour`/`COLOR0` multiplies (ChrLit has not been re-checked); `FogColor` is not tone-curved on the way in, the
curve is applied to the final result instead; and the normal target's
alpha is 1.0 where ChrLit writes 0.5.

Every one of the 337 DefaultLit permutations has a **unique** switch set, so there is no "typical"
one to model on. `MaterialColour` sits at 1008, `AlphaThreshold` at 1068 (block 66, component 3),
`MaterialEmissiveness` at 1040 and `clrScaleFactor` at 848.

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

So FFX water is: base texture (+ optional second texture) + two scrolling normal maps + specular
+ static cubemap reflection + optional scene-colour refraction + optional depth-masked soft
edges.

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
convention the vfx tint does. The skins sit slightly above the terrain, which is how the trick avoids
z-fighting, and their edges fade to nothing, so no edge is ever visible.

Note FFX has **no lighting pass** - DefaultLit has no `dot(N,L)`, lighting is baked into `COLOR0.rgb`
- so blending after lighting and before it are the same operation there. Under UE5's deferred
renderer they are not.

### The sheet draw state, measured (2026-08-17)

Read off the live `D3D11_DEPTH_STENCIL_DESC` / `D3D11_BLEND_DESC` / `D3D11_RASTERIZER_DESC` by
a probe since removed, not inferred. Every one of Besaid's 25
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
`clrScaleFactor`'s. DefaultLit also writes MRT1 = `normalize(TEXCOORD6)`, a world normal.

### No UE5 draw does the same (2026-08-17)

**No UE5 primitive both writes depth and blends its colour with what is behind it.** The base pass does not
blend; decals blend but write no depth and are stencil-gated to pixels other geometry wrote, so a sheet
over empty space is a hole; translucency blends but never writes scene depth. Mesh decals, translucency and
RVT ground blending (a top-down projection, where some skins are near-vertical) all failed on this.

## Two-sidedness

FFX **culls front faces, never back**. Across a full scene capture the only cull modes observed were
`CULL_FRONT` (single-sided) and `CULL_NONE` (two-sided); `CULL_BACK` never appears, and
`FrontCounterClockwise` is always false. "Single-sided" in FFX and in UE show *opposite* faces unless the
winding is flipped on the way.

| main | cull modes |
|---|---|
| DefaultLit | FRONT and NONE |
| ChrLit, Water, UvAnimation | FRONT |
| Prerendered, Vfxadditive, Vfxdttspecial, Unknown | NONE |

## Where the base texture is bound

`TextureSampler`'s bind point varies. Census over every unique pixel program in the 793 shipped shaders:

| main | `TextureSampler` at |
|---|---|
| ChrLit (1440 blobs), DefaultLit (74), UvAnimation, Prerendered | t0 only |
| Water | t0 ×6, **t2 ×8, t4 ×2** |
| Ice | t0 ×3, **t2 ×5** |
| `vfxadditive`, `vfxadditivenclip`, `vfxdefault`, `vfxdttspecial`, `vfxextendedalphamodulate`, `vfxshape` | **t1 only** |
