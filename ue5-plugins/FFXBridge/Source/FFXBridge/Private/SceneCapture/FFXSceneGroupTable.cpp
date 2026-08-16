#include "SceneCapture/FFXSceneGroupTable.h"

#include "SceneCapture/FFXSceneGroupKey.h"

bool FFXSceneGroupTable::Record(int64 GroupKey, const FFXSceneGeometryStream::FDrawRange& Draw)
{
    const FGroupFacts* Previous = FactsByGroupKey.Find(GroupKey);
    const bool bChanged = Previous == nullptr
        || Previous->MaterialColour != Draw.MaterialColour
        || Previous->AlphaThreshold != Draw.AlphaThreshold;

    FGroupFacts& Facts = FactsByGroupKey.FindOrAdd(GroupKey);
    Facts.MaterialColour = Draw.MaterialColour;
    Facts.AlphaThreshold = Draw.AlphaThreshold;
    Facts.bDiscards      = Draw.bDiscards;
    Facts.bAlphaBlending = Draw.bAlphaBlending;

    // Sticky: a rebuild whose draws omit them must not blank the patch already stamped.
    if (Draw.bHasAnimLayers)
    {
        Facts.Anim.bPresent = true;
        for (int32 Layer = 0; Layer < FFXSceneGeometryStream::FDrawRange::AnimLayerCount; ++Layer)
        {
            Facts.Anim.Layers[Layer] = Draw.AnimLayers[Layer];
        }
    }

    return bChanged;
}

void FFXSceneGroupTable::Forget(int64 GroupKey)
{
    FactsByGroupKey.Remove(GroupKey);
}

const FLinearColor* FFXSceneGroupTable::MaterialColour(int64 GroupKey) const
{
    const FGroupFacts* Facts = FactsByGroupKey.Find(GroupKey);
    return Facts ? &Facts->MaterialColour : nullptr;
}

const FFXSceneGroupTable::FAnimLayers* FFXSceneGroupTable::AnimLayers(int64 GroupKey) const
{
    const FGroupFacts* Facts = FactsByGroupKey.Find(GroupKey);
    return Facts ? &Facts->Anim : nullptr;
}

float FFXSceneGroupTable::AlphaThreshold(int64 GroupKey) const
{
    const FGroupFacts* Facts = FactsByGroupKey.Find(GroupKey);
    return Facts ? Facts->AlphaThreshold : 0.0f;
}

// A discard only counts when the threshold can fire: FFX compiles discards sitting at threshold 0,
// where `alpha - 0 < 0` never holds. Masked wins over translucent, because masked writes depth.
bool FFXSceneGroupTable::IsTranslucent(int64 GroupKey) const
{
    // Water has no translucent material type or pass.
    if (FFXSceneGroupKey::Main(GroupKey) == EFFXMainShader::Water)
    {
        return false;
    }

    const FGroupFacts* Facts = FactsByGroupKey.Find(GroupKey);
    if (!Facts)
    {
        return false;
    }

    const bool bClips = Facts->bDiscards && Facts->AlphaThreshold > 0.0f;
    return Facts->bAlphaBlending && !bClips;
}
