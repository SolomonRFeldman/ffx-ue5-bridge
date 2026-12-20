#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimCurveTypes.h"

struct FPoseContext;

// Bot: Crossfades one body from the pose it last showed to its new one, each bone against its parent as FFX blends and
// each curve, over the blend FFX gives the clip it just started. For switches into, out of or between animations.
class FFFXPoseCrossfade
{
public:
    // Bot: From the last remembered pose; nothing fades when there is none.
    void Begin() { From = Shown; }
    void End() { From = FShownPose(); }
    void SetWeight(float InWeight) { Weight = InWeight; }
    bool IsFading() const { return Weight < 1.0f && !From.Bones.IsEmpty(); }

    // Bot: Any thread: fades InOut while fading, then remembers it as shown.
    void Apply(FPoseContext& InOut);
    // Bot: Any thread: the remembered pose, or the reference pose when there is none.
    void Hold(FPoseContext& Output) const;

private:
    struct FShownPose
    {
        // Bot: Local transforms by mesh bone, the reference pose where the LOD left a bone out.
        TArray<FTransform> Bones;
        FBlendedHeapCurve Curves;
    };

    FShownPose From;
    FShownPose Shown;
    float Weight = 1.0f;
};
