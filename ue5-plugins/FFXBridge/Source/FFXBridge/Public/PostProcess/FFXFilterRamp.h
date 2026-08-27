#pragma once

#include "CoreMinimal.h"

// Bot: A filter value FFX advances by a fixed amount each of its frames, expressed per second so it
// can run on UE5's clock between them. Anchored on the value FFX had at the joined frame, so the
// exact values are still FFX's; only the gaps are ours.
struct FFXFilterRamp
{
    float Value = 0.0f;
    float PerSecond = 0.0f;
    float Limit = 0.0f;

    float At(float Seconds) const
    {
        const float Advanced = Value + PerSecond * Seconds;

        return PerSecond >= 0.0f ? FMath::Min(Advanced, Limit) : FMath::Max(Advanced, Limit);
    }
};
