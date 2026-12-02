#pragma once

#include "CoreMinimal.h"

// Bot: FFX draws only at 16:9, letterboxing any other window, so UE5's view keeps its aspect and FFX's window is the
// 16:9 rectangle that fits in UE5's viewport.
namespace FFXScreenAspect
{
    constexpr float Ratio = 16.0f / 9.0f;

    inline FIntPoint FitInside(FIntPoint Viewport)
    {
        if (Viewport.X >= Viewport.Y * Ratio) return FIntPoint(FMath::RoundToInt32(Viewport.Y * Ratio), Viewport.Y);
        return FIntPoint(Viewport.X, FMath::RoundToInt32(Viewport.X / Ratio));
    }
}
