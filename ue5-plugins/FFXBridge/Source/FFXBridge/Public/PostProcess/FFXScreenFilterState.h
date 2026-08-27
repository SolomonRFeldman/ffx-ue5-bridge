#pragma once

#include "CoreMinimal.h"
#include "PostProcess/FFXScreenFilter.h"

// Bot: Values must match ScreenFilterDraw in the mod (PostProcess/ScreenFilterDraw.cs).
namespace EFFXFilterDraw
{
    constexpr uint8 BlendFrame   = 1 << 0;
    constexpr uint8 BrokenScreen = 1 << 1;
    constexpr uint8 ScreenCover  = 1 << 2;
}

struct FFXScreenFilterSlotState
{
    EFFXScreenFilterMode Mode = EFFXScreenFilterMode::CrossFade;
    bool bActive = false;
    FLinearColor Colour = FLinearColor::White;
    int16 Duration = 0;
    int16 FramesLeft = 0;
    int16 Target = 0;
    int16 Step = 0;
};

// Bot: Every filter slot as it stood on one FFX frame, stamped with the frameId the mirror stamps
// its pixels with; joining on that id lands a filter on the frame it belongs to.
struct FFXScreenFilterFrame
{
    static constexpr int32 SlotCount = 5;

    uint32 FrameId = 0;
    bool bValid = false;
    // Bot: Which post-process effects drew on this frame; see EFFXFilterDraw.
    uint8 FilterDraws = 0;

    // Bot: The flat colour FFX paints the screen out with; its alpha rides the blend.
    FLinearColor CoverColour = FLinearColor::Transparent;

    bool Drew(uint8 Which) const { return (FilterDraws & Which) != 0; }

    FFXScreenFilterSlotState Slots[SlotCount];
    const FFXScreenFilterSlotState* FindActive(EFFXScreenFilterMode Mode) const
    {
        for (const FFXScreenFilterSlotState& Slot : Slots)
        {
            if (Slot.bActive && Slot.Mode == Mode) return &Slot;
        }
        return nullptr;
    }
};
