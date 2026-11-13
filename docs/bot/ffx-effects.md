# FFX effects → UE5

Spell and vfx rendering. Separate from `ffx-shader-materials.md` on purpose: effects share almost
nothing with scene geometry, and do not go through materials at all. Everything here was established
from disassembly or measurement.

## Where it got to (2026-08-14)

Effects render in UE5 through **our own effect shaders**, drawn by a custom render pass — the
only path now, the mesh/material path no longer carries them.

Clut, ClutReversed and SubtractTarget are drawn too (2026-11-13), on per-draw cb0 blocks the mod
sends in the pack texture's row 1 (`EffectShadingConstants`). The models still dropped by
`FFXEffect.usf`'s `default:` split three ways:

- **Yiq** needs nothing but two more cb0 names in `EffectShadingConstants.Sets` (`YIQscale`,
  `YIQshift`): a hue shift that blends as `FFXEffectPremultiplied` does.
- **GroundSpecial, Video, Logo** need a second source the pass does not bind: a `CCTexture` read
  by pixel coordinate, three Y/U/V planes, and two Y/CbCr planes respectively. Note the capture
  records one texture id from **t1**, which for Video is the *U* plane.
- **WaterWithNormal, WaterWithNormalAdditive** are not composites at all — the first writes
  zero alpha and an encoded normal into a normal buffer. They need a different pass shape, not
  another shading model.

## Pipeline

**Mod (`fahrenheit/mods/ffx-ue5`)**

1. Fahrenheit's `DrawIndexed` hook fires **before** the game's draw (`invoke` then `chain_from`).
2. `SceneEffectClassifier` decides effect-or-not from three gates, all required: the pixel shader
   hashes into `FfxEffectShaderTable` (naming the shading model and artwork register), the vertex
   shader hashes into that table's world-space or screen-space set, and the draw is blended and does
   **not write depth** (depth tested read-only, or not tested at all: the `vfxnz*` shaders, which D3D11
   keeps from writing whatever their write mask says, and which UE5 draws without its depth test).
   FFX writes depth even for blended character surfaces, so the absent depth write is what separates
   effects from ordinary translucency; the vertex gate is what
   rejects the two depth clears, which run the same pixel shaders real particles do.
3. `EffectCapture.hlsl` (a real GS, not the VS-passthrough the scene path uses) is bound with
   stream output. It passes every original output through untouched — the game renders normally —
   and republishes `SV_POSITION` as `TEXCOORD3`/`TEXCOORD4`. The game's own draw produces the data.
   The subtract vertex shader (`c239776c`) emits its own `TEXCOORD3.zw` (screen position, packed
   beside the UV), so it gets `EffectScreenUvCapture.hlsl`, which passes that through and moves the
   copies to `TEXCOORD4`/`TEXCOORD5`; with the plain capture GS FFX's own subtract shader was
   mislinked while captured.
4. Per draw we record texture id (from **t1**), blend equation, vertex range.
5. At Present a compute shader packs the SO buffer into the shared RGBA32F texture. The effect blend
   rides in a side table in row 0's slack (4 draws per texel) because the flags word is full.
6. Soft-particle constants ride the draw's existing **scalar texel**: no vfx blob carries
   `MaterialColour` or `AlphaThreshold`, so effect draws take a material slot for
   `softParticleScale`/`Contrast`/`Enabled` alone. Measured across all 25 blobs that have them, the
   three are contiguous from offset 32, so one 16-byte block copy carries all three; the mod rejects
   any layout where they are not, rather than reading garbage.
7. Shading models with constants of their own (Clut's `colBs`/`colSs`/`lv`, SubtractTarget's
   `UvScaleBias`) send them as up to three 16-byte blocks in **row 1**, at the draw's three
   draw-table texels, with effect bit 18 set. Vertex rows start at row 2. UE5 skips, and warns once
   for, a Clut or SubtractTarget draw that arrives without them.
8. SubtractTarget's `TargetTexture` is t1, a frame-sized render target (RGBA8). UE5 stands in a copy
   of its frame taken before any effect draws; when FFX fills its own is not established. The intro's
   F/F/X letters are SubtractTarget draws, and in FFX they are see-through, a lighter version of the
   sky behind them. Measured in the intro logo: `UvScaleBias` is `(1,1,0,0)`, and Clut is the glint
   across the big logo (`colSs` white at alpha 128, `colBs` zero, `lv` sweeping −251 → +222,
   Additive).

**Crossing:** D3D11 shared NT handles opened in UE5's D3D12 device via `ID3D12DynamicRHI`.

**UE5 (`ue5-plugins/FFXBridge`)**

7. `FFXEffectDrawCollector` takes clip xyz (position slot) + clip w (colour slot .x), unprojects with
   `inverse(ViewProj)` from `FFXStreamCamera` — the camera that rendered those very vertices — then
   applies the FFX→UE world transform. Tint is unpacked from colour slot .y.
8. Batched by blend + texture into `FFXEffectRenderer::FFrameData`.
9. `FFXEffectRenderer` (an `FSceneViewExtension`) draws at `PrePostProcessPass_RenderThread` — after
   translucency, before post, where scene colour is final HDR and depth is readable. One RDG pass,
   one volatile vertex buffer, a PSO per distinct blend state, non-indexed triangle lists (stream
   output already de-indexed them). Positions are absolute world; the vertex shader adds UE's
   pre-view translation.

Unprojecting to world and re-projecting with **UE5's** camera is what makes this survive the camera
moving — the reason a 2D mirror was rejected.

## Facts worth not re-deriving

From disassembling the effect shaders (`fxc /dumpbin`; they are in neither the `.phyre` shader set
nor the magic DLLs, so dump the bytecode at `CreateVertexShader`/`CreatePixelShader`):

- **Vertex shader emits no world position.** `SV_POSITION = pos · WorldViewProjection` is the only
  position. `TEXCOORD1 = COLOR0 × 2` (the tint; PS2's `0x80 = 1.0`), `TEXCOORD2 = NORMAL`,
  `TEXCOORD0 = UV`. `TEXCOORD1.xyz = world position` is a **Phyre** convention and does not apply.
- **Two shading models**, and one material cannot serve both:
  - textured: `c = tex × tint; out = (min(c.rgb,1) × c.a, c.a)` — **premultiplied**
  - tint-only: `out = (tint.rgb, softFade × tint.a)` — **not** premultiplied, samples no artwork
- `ZBufferSampler` is **t0** (depth, for soft particles), `TextureSampler` is **t1**.
- **cb0 layout differs per shader** — `WorldViewProjection` at 128 in one, 192 in another. Read it
  from the shader's own RDEF (`DxbcConstantBuffer.TryFindVariableOffset`). Never hardcode.
- Vertex data is multi-stream in a 12 MB dynamic ring buffer: slot 0 `POSITION` (stride 12), slot 1
  `NORMAL`, slot 2 `COLOR` (16), slot 3 `TEXCOORD` (8), 32-bit indices. Reading the head of a slot
  gives another draw's sub-allocation — follow the index at `startIndexLocation`.
- At least one effect texture is **BC3 with black RGB** — an alpha mask. Measured: alpha decodes,
  RGB reads zero, and the source is ~43.75% non-zero bytes, consistent with one half of each
  16-byte block being empty.
- `Vfxdttspecial` was long recorded as needing the scene target bound as its source. **It does
  not** — `ps_1e9c12d4`/`ps_c79f7eb1` bind ordinary artwork as `TextureSampler` at t1 like every
  other blob. `SubtractTarget` (`ps_e4b890f6`) is the one that really binds the render target,
  under the name `TargetTexture`.
- **Three vfx vertex shaders emit NDC directly** (POSITION passed on, with a w of 1):
  `f4796bd5` vfxscreenfiltershader, `d2a6b8e4` vfxnoiseblurshader(+additive), `97deffc4` vfxfflogo.
  They are screen overlays, drawn with an identity transform rather than unprojected. The first two
  run models UE5 already draws (Modulate, ModulateFlipV). The two **depth clears** — `54b8d738`
  vfxzclearshader and `16deddc1` vfxperszclearshader — stay rejected; their pixel blob `738bf816`
  is excluded as well.

## Traps that cost real time

- **Idle vfx carry a zeroed `WorldViewProjection`** — all zeros but `row2.w = -1`, which turns any
  position into clip `(0,0,-1,0)`. That constant was mistaken for a broken capture across four
  different capture mechanisms. **Gate every effect probe on the loaded magic id**: read it at
  `0x864CA0`, valid only while the module word at `0x864CA8` is not `-1` (Ghidra `0x00C64CA0` /
  `0x00C64CA8`, written by `MagicFile::setMagicId` and `MagicFile::Load`). The id is set first and
  stands alone while the DLL is still loading, when nothing has drawn yet.
- Stream-output declarations: naming **one semantic twice** (xyz in one entry, w in another)
  silently delivers only one of them; and fxc **packs a scalar output** into a neighbour's spare
  component, after which a stream-output entry for it is rejected with `E_INVALIDARG`. Declare such
  outputs `float4` and splat.
- `DrawPrimitive(BaseVertexIndex, NumPrimitives, NumInstances)` — the first argument counts
  **vertices**. Passing `FirstVertex / 3` makes every batch after the first read the wrong data.
- Global shaders must register at **`PostConfigInit`**, and `FFXBridge` cannot load that early
  because it depends on the `ProceduralMeshComponent` plugin. Hence the small `FFXBridgeShaders`
  module. `DECLARE_EXPORTED_GLOBAL_SHADER` already exports its members — do **not** also put the
  API macro on the class (C2487).
- UE5 renders in **translated world space**. Use `GetTranslatedWorldToClip()` and add
  `GetPreViewTranslation()` to the positions; absolute world drifts as the camera leaves the origin.
- Deploy **`Shaders/` as well as `Source/`**, or `/FFXBridge/FFXEffect.usf` resolves to nothing.
- **FFX's depth linearisation doesn't carry over to UE.** It assumes
  FFX's *forward-Z* buffer (near=0, far=1) and returns `viewZ/near`. UE's buffer is **reverse-Z**, so
  feeding it in inverts the mapping and flips the sign of `sceneLinear - pixelLinear` — the fade
  fires in front of geometry instead of behind it. Linearise with UE's own
  `InvDeviceZToWorldZTransform`, then scale cm into near-plane units. This bit the soft-particle fade
  and would bite any other depth-reading model the same way.
- `ConvertFromDeviceZ` reads the **View uniform buffer**, which the effect pass does not bind. Pass
  `FSceneView::InvDeviceZToWorldZTransform` as a parameter and inline the formula instead.
- **No sampled draw enables soft particles** — and the sample is small, so this is not "FFX never
  does". Probing cb0 live across 3 spells (of 581), 8 of the 16 soft-capable shading models, idle
  vfx and casts, `softParticleScale`/`Contrast`/`Enabled` read exactly zero every time, while the
  surrounding cb0 was ~70% populated. That control matters: it proves the **read** was sound, so the
  zeros are real rather than an artifact. What it does not cover: the probe deduped on
  `(magic id, variant)`, so only the *first* draw of each pair was ever read — a fade switched on
  partway through an animation would not have shown up. Never observed at all: `Clut`,
  `ClutReversed`, `ExtendedAlpha*`, `TintExtendedAlpha*`, `TintPremultipliedClamped`, `Yiq`.
  To settle it properly, invert the probe: always log `enabled != 0`, dedup only the zeros, and let
  a full play session be the sample.
- FFX's projection: **near = 1.0 FFX unit, far/near = 65536**, derived as `n = -M[3][2]/M[2][2]` and
  confirmed live. `far/near` measures as 65537 from a float32 matrix — `M22/(M22-1)` amplifies
  rounding when `M22 ≈ 1.0000153`, so that is the expected reading for a true 65536.

## Next steps, roughly in order

1. **Yiq** — add its cb0 names to `EffectShadingConstants.Sets` and a case to the shader.
2. **Depth sorting between overlapping alpha-blended batches.** Additive is order-independent and
   fine; the others render in FFX's capture order with no sorting.
3. **Longer term: Niagara per spell**, keyed off the magic id. This vanilla path is the scaffold —
   render vanilla by default, suppress per spell as Niagara systems are authored. Reimplementing
   the *vertex generation* instead would mean the PS2 particle VM across 581 DLLs. The running game
   already generates the vertices, so it is the expensive route to where Niagara arrives more cheaply.

## Rebuilding

```powershell
.\fahrenheit\mods\ffx-ue5\build.ps1        # mod -> fahrenheit/mods/ffx-ue5/bin
# then the harness's start_ffx and start_ue5 deploy the mod and the plugin (AGENTS.md)
```

Effect geometry updates at FFX's tick rate — particle *motion* steps even though camera motion is
smooth, because positions are re-projected with UE's camera every frame.
