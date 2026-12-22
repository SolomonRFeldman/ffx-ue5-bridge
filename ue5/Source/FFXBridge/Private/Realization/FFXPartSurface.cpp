#include "Realization/FFXPartSurface.h"

#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Realization/FFXTextureAlphaReader.h"

namespace
{
    // Bot: M_FFXRealizedSolid's SolidAlpha: from here up it shows a pixel as solid.
    constexpr float SolidAlpha = 0.9f;
    constexpr float ClearAlpha = 0.02f;

    // Bot: A triangle's samples lie on a grid of this many steps along each edge, pulled in off its edges.
    constexpr int32 SampleSteps = 4;
    constexpr float EdgeInset   = 0.02f;
}

FFFXPartSurface FFFXPartSurface::Of(const FFFXMeshSegment& Segment)
{
    FFFXPartSurface Surface;
    if (Segment.UVs.Num() != Segment.Positions.Num()) return Surface;

    double Area = 0.0;
    for (int32 Corner = 0; Corner + 2 < Segment.Indices.Num(); Corner += 3)
    {
        const uint16 A = Segment.Indices[Corner], B = Segment.Indices[Corner + 1], C = Segment.Indices[Corner + 2];
        FTriangle& Triangle = Surface.Triangles.AddDefaulted_GetRef();
        Triangle.UVs[0] = Segment.UVs[A];
        Triangle.UVs[1] = Segment.UVs[B];
        Triangle.UVs[2] = Segment.UVs[C];
        Triangle.AreaShare = FVector3f::CrossProduct(Segment.Positions[B] - Segment.Positions[A], Segment.Positions[C] - Segment.Positions[A]).Size();
        Area += Triangle.AreaShare;
    }
    if (Area > 0.0)
    {
        for (FTriangle& Triangle : Surface.Triangles) Triangle.AreaShare /= Area;
    }
    return Surface;
}

float FFFXPartSurface::SheerShare(const FFFXTextureAlpha& Texture, float AlphaThreshold) const
{
    constexpr int32 SamplesPerTriangle = (SampleSteps + 1) * (SampleSteps + 2) / 2;
    const float Clear = FMath::Max(ClearAlpha, AlphaThreshold);

    float Share = 0.0f;
    for (const FTriangle& Triangle : Triangles)
    {
        int32 Sheer = 0;
        for (int32 A = 0; A <= SampleSteps; ++A)
        {
            for (int32 B = 0; A + B <= SampleSteps; ++B)
            {
                const auto Inset = [](int32 Step) { return FMath::Lerp(EdgeInset, 1.0f - 2.0f * EdgeInset, static_cast<float>(Step) / SampleSteps); };
                const float ToA = Inset(A), ToB = Inset(B);
                const float Alpha = Texture.At(Triangle.UVs[0] * ToA + Triangle.UVs[1] * ToB + Triangle.UVs[2] * (1.0f - ToA - ToB));
                if (Alpha >= Clear && Alpha < SolidAlpha) ++Sheer;
            }
        }
        Share += Triangle.AreaShare * Sheer / SamplesPerTriangle;
    }
    return Share;
}
