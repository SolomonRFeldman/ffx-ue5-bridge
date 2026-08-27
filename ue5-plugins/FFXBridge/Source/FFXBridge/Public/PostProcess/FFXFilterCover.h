#pragma once

#include "CoreMinimal.h"
#include "PostProcess/FFXScreenFilterState.h"

// Bot: FFX's cover filters. The fades, the flash and the two overlays are one operation - a
// full-screen tint whose alpha follows the slot's own frame counter - so a slot's cover is a
// function of its state that frame. CrossFade and BlendFrame are render passes, not covers.
namespace FFXFilterCover
{
    FFXBRIDGE_API FLinearColor Of(const FFXScreenFilterSlotState& Slot, float SecondsSinceFrame);
}
