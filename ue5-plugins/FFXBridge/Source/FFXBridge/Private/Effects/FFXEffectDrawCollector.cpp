#include "Effects/FFXEffectDrawCollector.h"

#include "Effects/FFXEffectTextureCache.h"
#include "FFXMirrorTexture.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    using FDrawRange = FFXEffectFrameStream::FDrawRange;

    // Bot: Tint rgb is quantised beside clip w: r + g*256 + b*65536 over 8-bit channels, halved on the
    // way in so COLOR0's overbright range survives. Alpha rides uncompressed in the third component.
    FLinearColor UnpackTint(const FVector3f& Colour)
    {
        const float Packed = Colour.Y;
        const float R = FMath::Fmod(Packed, 256.0f);
        const float G = FMath::Fmod(FMath::FloorToFloat(Packed / 256.0f), 256.0f);
        const float B = FMath::FloorToFloat(Packed / 65536.0f);

        constexpr float Decode = 2.0f / 255.0f;
        return FLinearColor(R * Decode, G * Decode, B * Decode, Colour.Z);
    }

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

    FTextureRHIRef ResolveBatchTexture(UFFXEffectTextureCache* TextureCache, int32 TextureId)
    {
        UFFXMirrorTexture* Mirror = TextureCache ? TextureCache->Touch(TextureId) : nullptr;
        return Mirror ? Mirror->GetExternalTextureRHI() : FTextureRHIRef();
    }

    // Bot: A draw reserves stream-output room for every vertex it indexes, but the capture shader
    // drops whole triangles, and the mod zeroes the unwritten tail - which arrives here as w = 0.
    bool TryUnprojectCorner(
        const FFXEffectFrameStream::FFrame& Frame, const FMatrix& InverseViewProjection, int32 Index,
        FVector& OutCorner)
    {
        // Bot: Clip w rides in the colour slot's first component; the tint is packed in the second.
        const FVector3f& Position = Frame.Positions[Index];
        const float      ClipW    = Frame.Colors[Index].X;

        if (!(FMath::Abs(ClipW) > 0.0f))   // Bot: also catches NaN
        {
            return false;
        }

        const FVector4 Unprojected = InverseViewProjection.TransformFVector4(
            FVector4(Position.X, Position.Y, Position.Z, ClipW));

        if (!(FMath::Abs(Unprojected.W) > UE_SMALL_NUMBER))
        {
            return false;
        }

        OutCorner = FVector(Unprojected) / Unprojected.W;
        return !OutCorner.ContainsNaN();
    }

    // Bot: These permutations sample with V flipped; the flip is in their vertex-to-pixel path, not in
    // their shading.
    bool SamplesWithFlippedV(EFFXEffectVariant Variant)
    {
        return Variant == EFFXEffectVariant::ModulateFlipV
            || Variant == EFFXEffectVariant::ModulateOpaqueTextureFlipV
            || Variant == EFFXEffectVariant::DttSpecialLower
            || Variant == EFFXEffectVariant::DttSpecialUpper;
    }

    // Bot: A vertex shader emitting NDC writes a literal w of 1, so a draw whose every written vertex
    // carries it never had a projection to undo. Dropped triangles arrive as w = 0 and say nothing.
    bool WritesNormalisedDeviceCoordinates(
        const FFXEffectFrameStream::FFrame& Frame, const FDrawRange& Draw, int32 UsableVertices)
    {
        constexpr float Tolerance = 1.0e-4f;

        bool bAnyWritten = false;
        for (int32 Offset = 0; Offset < UsableVertices; ++Offset)
        {
            const float ClipW = Frame.Colors[static_cast<int32>(Draw.FirstVertex) + Offset].X;
            if (!(FMath::Abs(ClipW) > 0.0f)) continue;

            if (FMath::Abs(ClipW - 1.0f) > Tolerance) return false;
            bAnyWritten = true;
        }
        return bAnyWritten;
    }
}

FFXEffectRenderer::FFrameData FFXEffectDrawCollector::Collect(
    const FFXEffectFrameStream::FFrame& Frame,
    const FFXStreamCamera& Camera,
    UFFXEffectTextureCache* TextureCache)
{
    FFXEffectRenderer::FFrameData Data;
    Data.DepthUnitScale = Camera.GetDepthUnitScale();

    const FQuat Rotation = FFXWorldTransform::Rotation();
    constexpr float PositionScale = FFXWorldTransform::PositionScale;

    const FMatrix& InverseViewProjection = Camera.GetInverseViewProjection();

    const auto EmitCorner = [&Frame, &Data](
        int32 Index, const FVector3f& Position, bool bFlipV, bool bSamplesHeldFrame)
    {
        const FVector2f& Captured = Frame.UVs[Index];
        const FVector3f& Clip     = Frame.Positions[Index];
        const float      ClipW    = Frame.Colors[Index].X;

        FFFXEffectVertex& Vertex = Data.Vertices.AddDefaulted_GetRef();
        Vertex.Position = Position;
        Vertex.Uv       = bFlipV ? FVector2f(Captured.X, 1.0f - Captured.Y) : Captured;
        Vertex.Tint     = UnpackTint(Frame.Colors[Index]);
        Vertex.FfxClip  = bSamplesHeldFrame ? FVector3f(Clip.X, Clip.Y, ClipW) : FVector3f::ZeroVector;
    };

    for (const FDrawRange& Draw : Frame.Draws)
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

        const bool bScreenSpace = Effect.bScreenSpace
                               || WritesNormalisedDeviceCoordinates(Frame, Draw, Usable);

        if (!bScreenSpace && !Camera.HasInverseViewProjection()) continue;

        FFXEffectRenderer::FBatch Batch;
        Batch.FirstVertex  = Data.Vertices.Num();
        Batch.Blend        = Effect.Blend;
        Batch.Variant      = Effect.Variant;
        Batch.bScreenSpace = bScreenSpace;
        Batch.bIgnoresDepth = Effect.bIgnoresDepth;

        Batch.bSoftParticleEnabled = Effect.bSoftParticleEnabled
                                  && !bScreenSpace
                                  && Data.DepthUnitScale > 0.0f;
        Batch.SoftParticleScale    = Effect.SoftParticleScale;
        Batch.SoftParticleContrast = Effect.SoftParticleContrast;
        Batch.bFrozenFrame         = Effect.bFrozenFrame;
        Batch.FrameCopySource      = Effect.FrameCopySource;
        Batch.LayerRun             = Draw.LayerRun;
        FMemory::Memcpy(Batch.EffectConstants, Effect.EffectConstants, sizeof(Batch.EffectConstants));
        Batch.Texture              = Effect.bFrozenFrame || Batch.SamplesHeldFrame()
                                   ? FTextureRHIRef()
                                   : ResolveBatchTexture(TextureCache, Draw.TextureId);

        const bool bFlipV = SamplesWithFlippedV(Effect.Variant);

        // Bot: A triangle at a time, never a vertex at a time: dropping one vertex would shift every
        // vertex after it into the wrong triangle.
        for (int32 Triangle = 0; Triangle < Usable / 3; ++Triangle)
        {
            const int32 Base = static_cast<int32>(Draw.FirstVertex) + Triangle * 3;

            // Bot: Already NDC, and the vertex shader wrote a literal w of 1 - nothing to unproject.
            if (bScreenSpace)
            {
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    EmitCorner(Base + Corner, Frame.Positions[Base + Corner], bFlipV, Batch.SamplesHeldFrame());
                }
                continue;
            }

            FVector Corners[3];
            bool bUsable = true;
            for (int32 Corner = 0; Corner < 3 && bUsable; ++Corner)
            {
                bUsable = TryUnprojectCorner(
                    Frame, InverseViewProjection, Base + Corner, Corners[Corner]);
            }

            if (!bUsable) continue;

            // Bot: Taken as world, where the mesh path hands the identical value to CreateMeshSection
            // as component-local. The two agree only while that component sits at the origin.
            for (int32 Corner = 0; Corner < 3; ++Corner)
            {
                const FVector& Source = Corners[Corner];
                const FVector World = Rotation.RotateVector(
                    FVector(Source.X * PositionScale, Source.Y * PositionScale, Source.Z * PositionScale));

                EmitCorner(Base + Corner, static_cast<FVector3f>(World), bFlipV, Batch.SamplesHeldFrame());
            }
        }

        Batch.VertexCount = Data.Vertices.Num() - Batch.FirstVertex;
        if (Batch.VertexCount >= 3)
        {
            AppendBatch(
                Effect.bTransitionLayer ? Data.TransitionBatches
                : Effect.bDistortionLayer ? Data.DistortionBatches
                : Effect.bTransparentLayer ? Data.TransparentPassBatches
                : Data.Batches,
                Batch);
        }
    }

    return Data;
}
