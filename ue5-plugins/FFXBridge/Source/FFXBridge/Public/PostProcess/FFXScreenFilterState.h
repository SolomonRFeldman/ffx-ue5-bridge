#pragma once

#include "CoreMinimal.h"
#include "PostProcess/FFXScreenFilter.h"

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
    bool bComposited = false;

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
