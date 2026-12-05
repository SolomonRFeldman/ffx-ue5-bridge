#pragma once

#include "CoreMinimal.h"

// Bot: The one grip every weapon's FFX_AttachPoint and every hand's FFX_WeaponHand share, so any weapon sits right in any hand:
// a weapon lying in the hand as Tidus's sword does in the grip placed by hand on BP_Tidus's MetaHuman. FFX's own hands are
// measured from it too, on FFX's palm, so a hand holds a weapon off it just as FFX's does.
namespace FFXGripStandard
{
    // Bot: That grip (hand_r P 10.18 Y -11.59 R 167.63) in the hand's palm frame, its location in palm lengths: slid along
    // the shaft from where it was placed (hand_r (-7, 3, 5)) to where FFX's Tidus closes his fist on it.
    extern const FTransform GripInPalm;
}
