#include "Effects/FFXEffectDrawCollector.h"

#include "Effects/FFXEffectTextureCache.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    // Bot: Consecutive draws differing in nothing but their vertex range are one draw.
    bool CanMerge(const FFXEffectRenderer::FBatch& Last, const FFXEffectRenderer::FBatch& Next)
    {
        return Last.FirstVertex + Last.VertexCount == Next.FirstVertex
            && Last.Blend                == Next.Blend
            && Last.Variant              == Next.Variant
            && Last.bScreenSpace         == Next.bScreenSpace
            && Last.bIgnoresDepth        == Next.bIgnoresDepth
            && Last.bFrozenFrame         == Next.bFrozenFrame
            && Last.FrameCopySource      == Next.FrameCopySource
            && Last.LayerRun             == Next.LayerRun
            && Last.EntryOnBone          == Next.EntryOnBone
            && Last.Texture              == Next.Texture
            && Last.bSoftParticleEnabled == Next.bSoftParticleEnabled
            && Last.SoftParticleScale    == Next.SoftParticleScale
            && Last.SoftParticleContrast == Next.SoftParticleContrast
            && FMemory::Memcmp(Last.EffectConstants, Next.EffectConstants, sizeof(Last.EffectConstants)) == 0;
    }

    bool NeedsEffectConstants(EFFXEffectVariant Variant)
    {
        return Variant == EFFXEffectVariant::Clut
            || Variant == EFFXEffectVariant::ClutReversed
            || Variant == EFFXEffectVariant::SubtractTarget;
    }

    // Bot: The mod sends them for every pixel shader whose reflection data holds them, so a draw
    // without is a blob that keeps them elsewhere; it stays undrawn rather than shaded from zeros.
    void WarnMissingEffectConstantsOnce(EFFXEffectVariant Variant)
    {
        static TSet<EFFXEffectVariant> Warned;
        if (Warned.Contains(Variant)) return;

        Warned.Add(Variant);
        UE_LOG(LogTemp, Warning,
            TEXT("FFXBridge: [effects] shading model %d arrived without its cb0 constants; its draws are skipped"),
            static_cast<int32>(Variant));
    }

    void AppendBatch(TArray<FFXEffectRenderer::FBatch>& Batches, const FFXEffectRenderer::FBatch& Batch)
    {
        if (!Batches.IsEmpty() && CanMerge(Batches.Last(), Batch))
        {
            Batches.Last().VertexCount += Batch.VertexCount;
            return;
        }

        Batches.Add(Batch);
    }
}

FFXEffectRenderer::FFrameData FFXEffectDrawCollector::Collect(
    const FFXEffectFrame& Frame,
    const FFXStreamCamera& Camera,
    FFXEffectTextureCache& TextureCache)
{
    FFXEffectRenderer::FFrameData Data;
    Data.DepthUnitScale = Camera.GetDepthUnitScale();
    if (Camera.HasInverseViewProjection()) Data.FfxClipToWorld = Camera.GetInverseViewProjection() * FFXWorldTransform::PointMatrix();

    for (const FFXEffectFrameDraw& Draw : Frame.Draws)
    {
        const FFXEffectDraw& Effect = Draw.Effect;

        if (!Effect.IsEffect()) continue;

        if (NeedsEffectConstants(Effect.Variant) && !Effect.bHasEffectConstants)
        {
            WarnMissingEffectConstantsOnce(Effect.Variant);
            continue;
        }

        const int32 Usable = (static_cast<int32>(Draw.VertexCount) / 3) * 3;
        if (Usable < 3) continue;

        FFXEffectRenderer::FBatch Batch;
        Batch.FirstVertex   = static_cast<int32>(Draw.FirstVertex);
        Batch.VertexCount   = Usable;
        Batch.Blend         = Effect.Blend;
        Batch.Variant       = Effect.Variant;
        Batch.bScreenSpace  = Effect.bScreenSpace;
        Batch.bIgnoresDepth = Effect.bIgnoresDepth;

        Batch.bSoftParticleEnabled = Effect.bSoftParticleEnabled
                                  && !Effect.bScreenSpace
                                  && Data.DepthUnitScale > 0.0f;
        Batch.SoftParticleScale    = Effect.SoftParticleScale;
        Batch.SoftParticleContrast = Effect.SoftParticleContrast;
        Batch.bFrozenFrame         = Effect.bFrozenFrame;
        Batch.FrameCopySource      = Effect.FrameCopySource;
        Batch.LayerRun             = Draw.LayerRun;
        Batch.EntryOnBone          = Draw.EntryOnBone;
        FMemory::Memcpy(Batch.EffectConstants, Effect.EffectConstants, sizeof(Batch.EffectConstants));
        Batch.Texture              = Effect.bFrozenFrame || Batch.SamplesHeldFrame()
                                   ? FTextureRHIRef()
                                   : TextureCache.Touch(Draw.TextureId);

        AppendBatch(
            Effect.bTransitionLayer ? Data.TransitionBatches
            : Effect.bDistortionLayer ? Data.DistortionBatches
            : Effect.bTransparentLayer ? Data.TransparentPassBatches
            : Data.Batches,
            Batch);
    }

    return Data;
}
