#pragma once

#include "CoreMinimal.h"

// Bot: FFX draws only at 16:9 and rounds its own letterbox, so its scene fills its window to the pixel only at whole
// 16x9 steps. FFX's screen is the largest such rectangle centred in UE5's viewport: FFX's window is that size and UE5
// draws its view into it, so the mirror lands pixel for pixel.
namespace FFXScreenAspect
{
    constexpr float Ratio = 16.0f / 9.0f;

    inline FIntRect FitInside(FIntPoint Viewport)
    {
        const int32 Steps = FMath::Min(Viewport.X / 16, Viewport.Y / 9);
        const FIntPoint Size(Steps * 16, Steps * 9);
        const FIntPoint Min = (Viewport - Size) / 2;
        return FIntRect(Min, Min + Size);
    }
}
