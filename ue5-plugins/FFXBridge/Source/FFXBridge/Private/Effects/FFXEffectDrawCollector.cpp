#include "Effects/FFXEffectDrawCollector.h"

#include "FFXMirrorTexture.h"
#include "SceneCapture/FFXSceneMaterialBinder.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    using FDrawRange = FFXSceneGeometryStream::FDrawRange;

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

    FTextureRHIRef ResolveBatchTexture(UFFXSceneMaterialBinder* MaterialBinder, int32 TextureId)
    {
        UFFXMirrorTexture* Mirror = MaterialBinder ? MaterialBinder->TouchEffectTexture(TextureId) : nullptr;
        if (!Mirror || !Mirror->GetResource())
        {
            return nullptr;
        }
        return Mirror->GetResource()->TextureRHI;
    }

    // Bot: A draw reserves stream-output room for every vertex it indexes, but the capture shader
    // drops whole triangles, and the mod zeroes the unwritten tail - which arrives here as w = 0.
    bool TryUnprojectCorner(
        const FFXSceneGeometryStream::FFrame& Frame, const FMatrix& InverseViewProjection, int32 Index,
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
}

FFXEffectRenderer::FFrameData FFXEffectDrawCollector::Collect(
    const FFXSceneGeometryStream::FFrame& Frame,
    const FFXStreamCamera& Camera,
    UFFXSceneMaterialBinder* MaterialBinder)
{
    FFXEffectRenderer::FFrameData Data;
    Data.DepthUnitScale = Camera.GetDepthUnitScale();

    const FQuat Rotation = FFXWorldTransform::Rotation();
    constexpr float PositionScale = FFXWorldTransform::PositionScale;

    const FMatrix& InverseViewProjection = Camera.GetInverseViewProjection();

    const auto EmitCorner = [&Frame, &Data](int32 Index, const FVector3f& Position)
    {
        FFFXEffectVertex& Vertex = Data.Vertices.AddDefaulted_GetRef();
        Vertex.Position = Position;
        Vertex.Uv       = Frame.UVs[Index];
        Vertex.Tint     = UnpackTint(Frame.Colors[Index]);
    };

    for (const FDrawRange& Draw : Frame.Draws)
    {
        const FFXEffectDraw& Effect = Draw.Effect;

        if (!Effect.IsEffect()) continue;
        if (!Effect.bScreenSpace && !Camera.HasInverseViewProjection()) continue;

        const int32 Usable = (static_cast<int32>(Draw.VertexCount) / 3) * 3;
        if (Usable < 3) continue;

        FFXEffectRenderer::FBatch Batch;
        Batch.FirstVertex  = Data.Vertices.Num();
        Batch.Blend        = Effect.Blend;
        Batch.Variant      = Effect.Variant;
        Batch.bScreenSpace = Effect.bScreenSpace;

        Batch.bSoftParticleEnabled = Effect.bSoftParticleEnabled
                                  && !Effect.bScreenSpace
                                  && Data.DepthUnitScale > 0.0f;
        Batch.SoftParticleScale    = Effect.SoftParticleScale;
        Batch.SoftParticleContrast = Effect.SoftParticleContrast;
        Batch.Texture              = ResolveBatchTexture(MaterialBinder, Draw.TextureId);

        // Bot: A triangle at a time, never a vertex at a time: dropping one vertex would shift every
        // vertex after it into the wrong triangle.
        for (int32 Triangle = 0; Triangle < Usable / 3; ++Triangle)
        {
            const int32 Base = static_cast<int32>(Draw.FirstVertex) + Triangle * 3;

            // Bot: Already NDC, and the vertex shader wrote a literal w of 1 - nothing to unproject.
            if (Effect.bScreenSpace)
            {
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    EmitCorner(Base + Corner, Frame.Positions[Base + Corner]);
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

                EmitCorner(Base + Corner, static_cast<FVector3f>(World));
            }
        }

        Batch.VertexCount = Data.Vertices.Num() - Batch.FirstVertex;
        if (Batch.VertexCount >= 3)
        {
            Data.Batches.Add(Batch);
        }
    }

    return Data;
}
