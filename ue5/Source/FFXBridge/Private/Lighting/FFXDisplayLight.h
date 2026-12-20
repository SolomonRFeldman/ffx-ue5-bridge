#pragma once

#include "CoreMinimal.h"

// Bot: FFX multiplies a texture by its light on display (gamma-encoded) values, UE5 on linear ones. A light FFX applies
// as L shows the same in UE5 as L^2.2: applied linearly, L itself would show as L^(1/2.2), brighter and greyer below 1.
namespace FFXDisplayLight
{
    inline constexpr float DisplayGamma = 2.2f;

    inline float ToLinear(float Light)
    {
        return FMath::Pow(FMath::Max(Light, 0.0f), DisplayGamma);
    }

    inline FLinearColor ToLinear(const FLinearColor& Light)
    {
        return FLinearColor(ToLinear(Light.R), ToLinear(Light.G), ToLinear(Light.B), Light.A);
    }
}
