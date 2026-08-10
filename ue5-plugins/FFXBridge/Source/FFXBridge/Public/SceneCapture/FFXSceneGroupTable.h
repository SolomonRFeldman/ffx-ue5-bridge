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

    void Record(int32 GroupKey, const FFXSceneGeometryStream::FDrawRange& Draw);
    void Forget(int32 GroupKey);

    const FLinearColor* MaterialColour(int32 GroupKey) const;
    const FAnimLayers*  AnimLayers(int32 GroupKey) const;

    float AlphaThreshold(int32 GroupKey) const;
    bool  IsTranslucent(int32 GroupKey) const;

private:
    struct FGroupFacts
    {
        FLinearColor MaterialColour = FLinearColor::White;
        float        AlphaThreshold = 0.0f;
        bool         bDiscards      = false;
        bool         bAlphaBlending = false;
        FAnimLayers  Anim;
    };

    TMap<int32, FGroupFacts> FactsByGroupKey;
};
