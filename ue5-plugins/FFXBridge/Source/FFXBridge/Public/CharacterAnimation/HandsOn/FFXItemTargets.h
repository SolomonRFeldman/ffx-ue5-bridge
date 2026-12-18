#pragma once

#include "CoreMinimal.h"

// Bot: Where a mesh's right hand goes this frame to hold an item FFX draws itself, in the mesh's component space.
struct FFXBRIDGE_API FFFXItemTargets
{
    // Bot: FFX's right-hand point (model point 5) as of FFX's last tick, which the mesh's weapon_r goes onto; unset while
    // nothing FFX draws hangs there.
    TOptional<FVector> FfxRightHand;

    // Bot: How much the arm reaches for the item.
    float HoldAlpha = 0.0f;
};
