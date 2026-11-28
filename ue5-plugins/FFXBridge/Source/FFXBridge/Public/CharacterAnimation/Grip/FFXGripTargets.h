#pragma once

#include "CoreMinimal.h"

// Bot: How a character's hands hold the weapon FFX gives it this frame, in its mesh's component space.
struct FFXBRIDGE_API FFFXGripTargets
{
    // Bot: The weapon hand bone's rotation that puts the weapon at FFX's angle.
    FRotator WeaponHandRotation = FRotator::ZeroRotator;

    // Bot: How much the weapon hand turns to it: 1 while the mesh holds FFX's weapon in that hand.
    float WeaponHandAlpha = 0.0f;

    // Bot: Where the off hand bone goes, relative to the weapon hand bone once it is turned.
    FTransform OffHandInWeaponHand;

    // Bot: The weapon's long axis, relative to the weapon hand bone once it is turned. An off hand out of reach slides
    // along it.
    FVector ShaftInWeaponHand = FVector::ForwardVector;

    // Bot: How much the off hand reaches for the weapon: 1 while FFX's off hand is on it.
    float OffHandAlpha = 0.0f;
};
