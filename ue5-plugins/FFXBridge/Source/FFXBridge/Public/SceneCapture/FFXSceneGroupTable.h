#pragma once

#include "CoreMinimal.h"
#include "SceneCapture/FFXSceneGeometryStream.h"

// The material facts a group's draws reported, refreshed every rebuild.
class FFXBRIDGE_API FFXSceneGroupTable
{
public:
    // CHR_TEXTURE_ANIMATION.
    struct FAnimLayers
    {
        FFXSceneGeometryStream::FDrawRange::FAnimLayer
            Layers[FFXSceneGeometryStream::FDrawRange::AnimLayerCount];
        bool bPresent = false;
    };

    /// <summary>Bot: Returns true when the facts a material is built from moved, so a bound one is stale.</summary>
    bool Record(int64 GroupKey, const FFXSceneGeometryStream::FDrawRange& Draw);
    void Forget(int64 GroupKey);

    const FLinearColor* MaterialColour(int64 GroupKey) const;
    const FAnimLayers*  AnimLayers(int64 GroupKey) const;

    float AlphaThreshold(int64 GroupKey) const;
    bool  IsTranslucent(int64 GroupKey) const;

private:
    struct FGroupFacts
    {
        FLinearColor MaterialColour = FLinearColor::White;
        float        AlphaThreshold = 0.0f;
        bool         bDiscards      = false;
        bool         bAlphaBlending = false;
        FAnimLayers  Anim;
    };

    TMap<int64, FGroupFacts> FactsByGroupKey;
};
