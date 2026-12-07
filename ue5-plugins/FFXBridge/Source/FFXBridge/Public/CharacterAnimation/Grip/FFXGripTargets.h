#pragma once

#include "CoreMinimal.h"

// Bot: How a character's hands hold the weapon FFX gives it this frame, in its mesh's component space.
struct FFXBRIDGE_API FFFXGripTargets
{
    // Bot: Where the weapon bone goes, relative to the weapon hand bone, while FFX's hold is on the weapon; unset, it
    // stays as animated.
    TOptional<FTransform> WeaponInWeaponHand;

    // Bot: Where the off hand bone goes, relative to the weapon hand bone.
    FTransform OffHandInWeaponHand;

    // Bot: The weapon's long axis, relative to the weapon hand bone. An off hand out of reach slides along it.
    FVector ShaftInWeaponHand = FVector::ForwardVector;

    // Bot: The range the off hand may slide from OffHandInWeaponHand along ShaftInWeaponHand to keep the arm's bend
    // (SlideBack <= 0 <= SlideAhead): on the weapon, on its own side of the weapon hand and clear of it.
    double OffHandSlideBack  = 0.0;
    double OffHandSlideAhead = 0.0;

    // Bot: How much the off hand reaches for the weapon: 1 while FFX's off hand is on it.
    float OffHandAlpha = 0.0f;
};
