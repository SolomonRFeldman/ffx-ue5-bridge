#pragma once

#include "CoreMinimal.h"

enum class EFFXControllerAxis : uint8
{
    LeftX,
    LeftY,
    RightX,
    RightY,
    LeftTrigger,
    RightTrigger,
    Count,
};

// Bot: What a controller has pressed: its buttons, a bit each in FFXSdlController's order, and its axes, sticks -1..1 with
// up positive and triggers 0..1.
struct FFXControllerState
{
    static constexpr int32 AxisCount = static_cast<int32>(EFFXControllerAxis::Count);

    uint32 Buttons = 0;
    float Axes[AxisCount] = {};

    float Axis(EFFXControllerAxis Which) const { return Axes[static_cast<int32>(Which)]; }
    float& Axis(EFFXControllerAxis Which) { return Axes[static_cast<int32>(Which)]; }

    // Bot: Both controllers' presses as one's: a button either holds, and each axis as whichever moved it further.
    void Merge(const FFXControllerState& Other)
    {
        Buttons |= Other.Buttons;
        for (int32 Index = 0; Index < AxisCount; ++Index)
        {
            if (FMath::Abs(Other.Axes[Index]) > FMath::Abs(Axes[Index])) Axes[Index] = Other.Axes[Index];
        }
    }

    // Bot: Whether the player did something since Before, past what a resting stick drifts.
    bool IsUsedSince(const FFXControllerState& Before) const
    {
        constexpr float Deliberate = 0.5f;
        if (Buttons & ~Before.Buttons) return true;
        for (int32 Index = 0; Index < AxisCount; ++Index)
        {
            if (FMath::Abs(Axes[Index]) > Deliberate && FMath::Abs(Before.Axes[Index]) <= Deliberate) return true;
        }
        return false;
    }
};
