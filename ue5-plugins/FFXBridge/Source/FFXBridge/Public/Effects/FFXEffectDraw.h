#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectBlend.g.h"
#include "Effects/FFXEffectVariant.g.h"
#include "UiCapture/FFXFrameLayers.h"

// Bot: What the mod's classifier decided about a draw. Blend None means ordinary geometry, bound for
// the mesh path. Mirrors SceneEffectDraw in the mod, which owns the wire values.
struct FFXEffectDraw
{
    static constexpr int32 EffectConstantBlocks = 3;

    EFFXEffectBlend   Blend   = EFFXEffectBlend::None;
    EFFXEffectVariant Variant = EFFXEffectVariant::None;

    // Bot: The vertex shader emitted NDC directly: not unprojected, drawn with identity.
    bool bScreenSpace = false;

    float SoftParticleScale    = 0.0f;
    float SoftParticleContrast = 1.0f;
    bool  bSoftParticleEnabled = false;

    // Bot: Samples the held snapshot of the composited scene instead of FFX artwork.
    bool  bFrozenFrame = false;

    // Bot: Drawn over the painted-out screen rather than into the frame that was frozen.
    bool  bTransitionLayer = false;
    bool  bDistortionLayer = false;
    // Bot: Drawn in FFX's transparent pass, after the copies FFX makes of the frame before it.
    bool  bTransparentLayer = false;

    // Bot: The held frame FFX bound as artwork (a refraction or distortion), None for art; UE5's copy of it is
    // sampled instead.
    EFFXHeldFrame FrameCopySource = EFFXHeldFrame::None;

    // Bot: FFX drew it with depth testing off, over everything already drawn.
    bool  bIgnoresDepth = false;

    // Bot: The shading model's own cb0 blocks, in the mod's EffectShadingConstants order: Clut's
    // colBs, colSs, lv, or SubtractTarget's UvScaleBias. Zero when the draw carried none.
    bool         bHasEffectConstants = false;
    FLinearColor EffectConstants[EffectConstantBlocks] = {};

    bool IsEffect() const { return Blend != EFFXEffectBlend::None; }

    // Bot: One float per draw in the effect table: blend bits 0-2, shading model 3-8, screen-space 9,
    // soft-particle present 10, frozen-frame source 14, transition layer 15, depth ignored 17,
    // effect constants present 18, distortion layer 19, the held frame a frame copy samples 20-22,
    // transparent layer 23.
    // One of blend/model without the other is a torn entry, and stays not-an-effect. Soft-particle
    // constants ride the draw's material scalars; effect constants are the draw's three texels in row 1.
    static FFXEffectDraw FromWireBits(uint32 Bits, const FLinearColor& Scalars, const FLinearColor* Constants)
    {
        const uint32 Blend   = Bits & 0x7u;
        const uint32 Variant = (Bits >> 3) & 0x3Fu;

        FFXEffectDraw Draw;
        if (Blend == 0 || Blend >= FFXEffectBlendCount || Variant == 0 || Variant > FFXEffectVariantMax)
        {
            return Draw;
        }

        Draw.Blend        = static_cast<EFFXEffectBlend>(Blend);
        Draw.Variant      = static_cast<EFFXEffectVariant>(Variant);
        Draw.bScreenSpace = (Bits & (1u << 9)) != 0;
        Draw.bFrozenFrame = (Bits & (1u << 14)) != 0;
        Draw.bTransitionLayer = (Bits & (1u << 15)) != 0;
        Draw.bIgnoresDepth = (Bits & (1u << 17)) != 0;
        Draw.bDistortionLayer = (Bits & (1u << 19)) != 0;
        Draw.FrameCopySource = static_cast<EFFXHeldFrame>((Bits >> 20) & 0x7u);
        Draw.bTransparentLayer = (Bits & (1u << 23)) != 0;

        if ((Bits & (1u << 18)) != 0)
        {
            Draw.bHasEffectConstants = true;
            for (int32 Block = 0; Block < EffectConstantBlocks; ++Block)
            {
                Draw.EffectConstants[Block] = Constants[Block];
            }
        }

        if ((Bits & (1u << 10)) != 0)
        {
            Draw.SoftParticleScale    = Scalars.R;
            Draw.SoftParticleContrast = Scalars.G;
            Draw.bSoftParticleEnabled = Scalars.B != 0.0f;
        }

        return Draw;
    }
};
