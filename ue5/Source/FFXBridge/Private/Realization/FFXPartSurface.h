#pragma once

#include "CoreMinimal.h"

struct FFFXMeshSegment;
struct FFFXTextureAlpha;

// Bot: Where one part of a realized model takes its texture from: each triangle's corners on it and its share of the
// part's area.
class FFFXPartSurface
{
public:
    static FFFXPartSurface Of(const FFFXMeshSegment& Segment);

    // Bot: How much of the part, 0 to 1, shows what is behind it when FFX blends it with this texture: neither solid nor
    // clear, nor below the alpha FFX discards at.
    float SheerShare(const FFFXTextureAlpha& Texture, float AlphaThreshold) const;

private:
    struct FTriangle
    {
        FVector2f UVs[3];
        float     AreaShare = 0.0f;
    };

    TArray<FTriangle> Triangles;
};
