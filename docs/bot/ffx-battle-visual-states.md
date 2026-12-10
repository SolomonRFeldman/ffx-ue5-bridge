# How FFX "changes" things in battle (statuses, spell darkening)

How FFX changes the look of characters and the scene for statuses (Stone, Zombie, Doom, Poison) and spells
(Ultima, Flare: "the field goes dark"). Found by decompiling FFX.exe and the magic DLLs and reading the
shipped shaders' RDEF and bytecode. Addresses are VAs in FFX.exe (image base 0x400000).

## Short answer

There is no single "battle effect material" in FFX. A change is one of four separate mechanisms:

1. **A battle-common effect bound to the character** (an aura): most statuses.
2. **Per-model colour controls in the character shader**: `hsv_scale`, `MaterialColour`, `GrayScaleParam`.
   Petrify and the PS2-era palette colour animations go through these.
3. **Scene-wide colour state** that spells set through the magic API: the map's `clrScaleFactor`, the
   background ambient and value, and fog.
4. **A spell that redraws the character itself with its own shader**: `MagicFile297` (stone texture) and
   `MagicFile249`.

Screen filters (fades, flashes, overlays) are a fifth, already mirrored: see `ffx-screen-filter-semantics`.

## 1. Status auras: battle-common effects

FFX's status-to-effect tables (`0xC423E8` permanent, `0xC42420` extra, `0xC42464` timed; 4 bytes each:
effNo normal, effNo underwater, 0, flags) give the battle-common effNo each status plays while it lasts:

| Status | effNo | Status | effNo |
|---|---|---|---|
| Zombie | 0x2D | Sleep | 0x18 |
| Poison | 0x17 | Silence | 0x19 |
| Confuse | 0x1D | Darkness | 0x1A |
| Berserk | 0x1B | Shell / Protect / Reflect | 0x0D / 0x0E / 0x0F |
| Auto-Life | 0x26 | NulFrost / NulBlaze / NulShock / NulTide | 0x10 / 0x11 / 0x12 / 0x13 |
| Defend | 0x15 | Regen | 0x0C |
| Sentinel | 0x16 | | |

No aura (0xFFFF): KO, Petrify, the four Breaks, Provoke, Threaten, Doom, Haste, Slow, Scan, the Distills,
Shield, Boost, Eject, Curse, Guard. These are ET-engine effects, already tracked by `BattleEffectTracker` and
replaceable by stand-ins keyed (battle common, effNo).

Doom's countdown is a number drawn over the character, not a material change.

## 2. Per-model colour controls (character shader)

`PhyreChrLitShader` (all 220 permutations) carries three per-model colour knobs. In
`phyrechrlitshader.fx#016ba2f9…` they apply in this order, after the texture and the six `CHR_TEXTURE_ANIMATION` patches:

1. `hsv_scale`, off when its `.w` is negative, shifts the colour's saturation by `.y` / 256 and its value by
   `.z` / 256. The hue shift (`.x`) is unused in this variant.
2. `MaterialColour` multiplies the colour, after `COLOR0`: tint and alpha.
3. `GrayScaleParam` blends it toward its luminance, after the fog and tone curve.

`hsv_scale` is read by 976 of ChrLit's pixel programs, `GrayScaleParam` by 2736 and `MaterialColour` by 3563.

**`hsv_scale` is the HD port of PS2 palette colour animation.** On PS2 a character's look was changed by
rewriting its CLUT through an HSV transform (`FUN_00807b70`). The motion-command interpreter `FUN_00808000`
drives it: op 0x1000 copies the model's CLUTs (`FUN_0083c710`, logged `status_stone=%d(Create)`), 0x2000
steps a colour animation (`FUN_00807870`), and 0x3000 restores (`FUN_0083c810`, `(Dispose)`). The HD port
keeps the CLUT code and also sends the same inputs to the shader: `FUN_00807870` calls `FUN_00643340`,
which writes `hsv_scale` into every material of the model. So petrify's greying is a per-model
saturation/value change, not a texture swap (measured below: saturation -1, value -1/16, over 8 frames).

The exe never names `GrayScaleParam`: no string and no hash of it is in FFX.exe. It keeps its authored value.

`MaterialColour` on characters is set per part (`FUN_0063bb30` / `FUN_0063bc80`, fades and hides) and per
model with `AddLgtClr` and `Shininess` (`FUN_006a9cd0`). `CharacterShadeCoeff` (`FUN_006aaef0`) is set with
the HSV value.

## 3. Scene-wide colour state from spells

Every magic DLL links a library of `Ego*` ops, each registered by name (`EgoBgAmb`, `EgoBgVal`, `EgoChrOvr`,
`EgoFlash`…), that call FFX through the API table `InitMagicPRX` receives (`0x00C64CE8`). The colour slots:

| Slot | FFX function | Effect |
|---|---|---|
| 0xC5C | `FUN_00643270` | background ambient RGB -> app (`DAT_00CC9CD8`) +0x50..0x58 (`EgoBgAmb`, lerped by the op) |
| 0x530 | `FUN_0090A040` | background value RGBA bytes `DAT_018DF178`, -> app +0x80 (not for magic 0x2C2) |
| 0x584 | `FUN_0090A270` | scale/offset applied to the background colour (`DAT_018DF00C`) |
| 0x42C / 0x43C | `FUN_00909E10` / `FUN_00909E20` | clear / set flags `DAT_018DED08` (bit 4 = use the scaled colour) |
| 0xA74 | `FUN_0090A2C0` | fog colour (only in fog mode 0xE0) |
| 0xC44 | `FUN_006431C0` | fog parameter (fog manager `DAT_00CE5170`) |
| 0xE94 | `FUN_00643670` | **map `clrScaleFactor` = RGB** (`FUN_0066D1D0`) |
| 0xC84 / 0xD24 | `FUN_00643630` / `FUN_006436A0` | **map `clrScaleFactor` *= RGB** (`FUN_0066D3B0`) |

`clrScaleFactor` is the one colour scale every map pixel shader reads (all 1346 used `PhyreDefaultLitShader`
pixel programs): `out = (tex * MaterialColour * vertexColour, fogged) * clrScaleFactor`, then the tone curve.
Map shaders have no ambient or light term, so scaling the map's colour is the only way a spell can darken the
arena's geometry. Spell start/stop also switches the fog manager's mode (`FUN_00642F10` from
`FUN_009DA7F0` / `FUN_009DA880`).

## 4. Spells that redraw the character

`magic_0297.dll` (a no-command magic next to Stone Gaze, 296) uses `MagicFile297.fx`, a skinned
character-forward shader with a `stoneSampler`: the stone look drawn over the model. `MagicFile249` serves a
monster Death. Loaded from `/Shaders/GCM/MagicFile249|297.cgfx.phyre` beside `CharacterBtmToTop`.

## Every runtime material write

Phyre parameters are looked up by name through `FUN_0056cbf0`; its 483 call sites (11 with computed names) are
every parameter FFX writes at runtime. Filtered to the ones a character or map material reads:

| Parameter | Read by | Writer | Who drives it |
|---|---|---|---|
| `hsv_scale` | ChrLit PS 976 | `FUN_00643340` | Motion ops 0x1000/0x2000/0x3000 (`FUN_00808000`); spell slots 0x564/0x570/0x574 |
| `MaterialColour` whole model = (1,1,1,a) | ChrLit PS 3563 | `FUN_0063b810` | Spell slot 0xD04; `FUN_00a6f4d0` (slot 0xB80) |
| `MaterialColour` per part | ChrLit PS | `FUN_0063bb30` / `FUN_0063bc80` | Battle actor update `FUN_0082ed50` every frame; spell slot 0x74C |
| `GradualFade_BasicAlpha/YCenter/ZCenter` | ChrLit PS 96 | `FUN_0063b5d0` | `FUN_00a76b60`, spell slot 0xB88 |
| `VertexColorOrigin/Modify/HeightNow/HeightGradient` | ChrLit VS 1172 | `FUN_00642110` | Spell slot 0xCC8 |
| `Ball_Center/Range/Rate` | ChrLit VS 42 | `FUN_00641e60` | Spell slot 0xE48 |
| `clipPlane` | ChrLit PS 488 | `FUN_0063d710` | Spell slot 0xE88 |
| `AlphaThreshold` -> 0 | ChrLit PS 3161 | `FUN_0063b9e0` | Spell slot 0xD08 |
| `CharacterAmbientLight/ShadeColor/ShadeCoeff`, `LgtMatClr/Vec` | ChrLit PS 2472 / VS 1172 | `FUN_006a96b0`, `FUN_006aaef0`, `FUN_006ab010`, `FUN_006aabf0` | Scene lighting, every frame |
| `GrayScaleParam` | ChrLit PS 2736 | none | Never written |
| `clrScaleFactor` | DefaultLit PS 1346, water, UV-anim, prerendered, ice, additive | `FUN_0066d1d0` / `FUN_0066d3b0` | Spell slots 0xE94 / 0xC84 / 0xD24 |
| `YIQscale/YIQshift` | DefaultLit PS 80, ice PS 8 | map +0xFC88..0xFCA4 via `FUN_00643b10` / `FUN_00643b30` | Battle actor command op 0x4C (`FUN_00809620`, table `0xC48E78`, interpreter `FUN_0080bd50`, also spell slot 0xB44) |
| `UVMorphWeight`, `VertexColorMorphWeight` | DefaultLit VS 30 / 158 | `FUN_006ac840`.. | Map animation |
| `fgEff` | every lit shader | `FUN_006e35c0` / `FUN_006e37d0` | Fog |

Spell API slots are offsets into the table at `0x00C64CE8`. Magic DLLs whose own code calls each rare slot
(magic id = DLL number; names from `extract/effects/spells.json`):

| Slot | Magic ids |
|---|---|
| 0x564 stone create, 0x570/0x574 palette colour animation | 275 Voodoo, 348 Metamorphosis, 353, 411 Fira Fury, 439 Thundaga Fury, 476, 618, 672, 674 Brimstone, 682/683 Lightning Bolt family, 700-703 Extract Power/Mana/Speed/Ability, 708 monster Death |
| 0xD04 whole-model alpha | 162, 350 Metamorphosis, 434/610 Zanmato, 565/644 slot reels, 586 monster Summon, 691-698 |
| 0xD08 alpha test off | 162, 350, 431 Kozuka, 586 |
| 0xCC8 vertex colour | 52/64 Threaten, 350, 430, 600 |
| 0xE48 Ball | 350, 708 |
| 0xE88 clip plane | 168, 434 Zanmato, 599, 610 |
| 0x74C part colour | 391/448 Slice & Dice, 529 monster Death |
| 0xD24 clrScaleFactor multiply B | 348, 350 |

The common slots (`clrScaleFactor` set 225 DLLs, multiply 125, background value 345, fog colour 116, background
ambient 122) sit in most DLLs; presence there does not prove use (see below: Ultima links BgAmb and never calls it).

## Live check (2026-11-27, bsil05_a)

| Spell (magic id) | What the probe logged |
|---|---|
| Flare (104) | `clrScaleFactor` set, down to 0.45 over ~95 frames and back; background colour (app +0x80) and fog colour follow |
| Ultima (106) | `clrScaleFactor` multiplied down to 0.2, background value and fog colour driven to black, every frame for 313 frames, then reset |
| Death (98) | `clrScaleFactor` multiplied 0.87 to 1.04 (a pulse) |
| Slow (14) | Nothing beyond the reset to 1.0 |

Played through the commandless magic slot (`FUN_00788c60` load, `FUN_00788d60` run, caster Yuna):

| Magic | Result |
|---|---|
| Stone Gaze (296) | `clrScaleFactor` set down to 0.25, held there about 30 frames with red above green and blue (0.25, 0.18, 0.18: a red tint), then back to 1. Nothing on the target's colour |
| 297 (stone shader) | Crashes 3 frames in: it reads an object position through API slot 0x38 (`FUN_0082ad00`) and gets null. It is the follow-up to a real petrify and needs state the status path sets up; it can't play alone |

## Petrify, measured (2026-11-29, Petrify Grenade from `battle_debug full_items`, Dingo + Water Flan)

The grenade plays magic 656. For each target, in one frame: `StoneCreate` then `StoneDispose` (CLUT copy reset),
`hsv_scale` reset to (0, 0, 0, -1), then eight `ClutAnim` steps, one per frame, each mirrored into `hsv_scale`:

| Frame | `hsv_scale` (x, y, z, w) |
|---|---|
| 0 | (0, -32, -2, 0) |
| 1..6 | y and z step by -32 and -2 |
| 7 | (0, -256, -16, 0) |

So petrify is a pure shader-parameter ramp over 8 frames (about 0.27 s): saturation offset -256/256 = -1 (fully
grey) and value offset -16/256 (about 6% darker). Hue is untouched. The texture stays; the 297 stone shader is not
used. Around 50 frames later the spell resets `clrScaleFactor` to 1 and sets the background value
(189, 211, 243, 128). Nothing else moved: no `MaterialColour` beyond the per-frame part writes, no clip, ball or
vertex colour.

No spell above called `hsv_scale`, Ball, vertex colour, clip plane, gradual fade or background ambient. Per-part
`MaterialColour` is written every frame for every battle model (36k calls).

## Real casts on the Water Flan, measured (2026-11-30, bsil05_00, `full_commands`, `mon_invincible`)

| Spell (magic id) | What it wrote on the flan's model |
|---|---|
| Threaten (52) | Vertex colour sweep: origin (1, 1, 1, 1), modify (0.31, 0.31, 0.86, 1), gradient 1.18; `HeightNow` falls from 12.7 to -7.35 render units over about 70 frames, then modify fades back to white |
| Extract Power (700) | Palette colour animation into `hsv_scale`: saturation -4, value +4 (per 256), 44 frames |
| Slice & Dice (80) | Per-part `MaterialColour` 1.047 -> 0.953, equal to the actor's shade colour |
| Fira Fury (411) | Scene only: `clrScaleFactor` multiply 0.95 for 30 frames |

The vertex colour sweep, from the ChrLit vertex program: `t = saturate((worldY - HeightNow) / HeightGradient)`,
`vertexColour = lerp(Origin, Modify, t)`, worldY the vertex's render-space y. The pixel program multiplies it in
with `MaterialColour`.

`MaterialColour` has two writers and the last call in a frame wins: the actor update (`FUN_0082ed50`) writes
the actor's shade colour (`chr_shade_r/g/b`) times how lit FFX finds the actor's spot (0.15 + 0.85 x actor+0x36C,
which FFX eases as the actor moves), with the actor's transparency as alpha, every frame, in the field too; and a
whole-model alpha (`FUN_0063b810`, writing (1, 1, 1, a)) shows only because spells call it after. `FUN_0063b810`
with a = 0 writes no colour; it unlinks the model's meshes (`FUN_0066d910`), and its flag check means a later call
with a > 0 doesn't relink them.

The mod takes the battle look from those writers (`ActorModelLooks`): `MaterialColour`, `hsv_scale` and the vertex
colour sweep, as FFX last wrote each, except that the actor update's colour is taken as the actor's shade and alpha
alone. The spot's light is lighting, so the battle look never carries it: on the field FFX Room Lights gives it (FFX's
walkmesh shade, through a light function on its key lights, and its average on the sky and point lights), and in
battle Room Lights applies no shade at all. Still not followed: Ball,
clip plane, gradual fade, alpha test off, and per-part colour (`FUN_0063bc80`).

Known gaps: a model hidden by whole-model alpha 0 shows again on UE5 at the next per-frame colour write, while FFX
keeps its meshes unlinked; a mesh a stand-in adds after its first look is applied gets the look only when it next
changes.
