#pragma once

#include "CoreMinimal.h"

// Bot: Where a character's off hand takes the weapon FFX gives it this frame, off the weapon bone the weapon rides, at the
// mesh's own scale.
struct FFXBRIDGE_API FFFXGripTargets
{
    // Bot: Where the off hand bone goes, relative to the weapon bone.
    FTransform OffHandInWeaponBone;

    // Bot: The weapon's long axis, relative to the weapon bone. An off hand out of reach slides along it.
    FVector ShaftInWeaponBone = FVector::ForwardVector;

    // Bot: The range the off hand may slide from OffHandInWeaponBone along ShaftInWeaponBone to keep the arm's bend
    // (SlideBack <= 0 <= SlideAhead): on the weapon, on its own side of the weapon hand and clear of it.
    double OffHandSlideBack  = 0.0;
    double OffHandSlideAhead = 0.0;

    // Bot: How much the off hand reaches for the weapon: 1 while FFX's off hand is on it.
    float OffHandAlpha = 0.0f;
};
