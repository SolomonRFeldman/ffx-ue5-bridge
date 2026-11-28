#pragma once

#include "CoreMinimal.h"

struct FFFXPalm;

// Bot: The one grip every weapon's FFX_AttachPoint and every hand's FFX_WeaponHand share, so any weapon sits right in any hand:
// a weapon lying in the hand as Tidus's sword does in the grip placed by hand on BP_Tidus's MetaHuman.
namespace FFXGripStandard
{
    // Bot: That grip (hand_r (-7, 3, 5), P 10.18 Y -11.59 R 167.63) in the hand's palm frame, its location in palm lengths.
    extern const FTransform GripInPalm;

    // Bot: The standard grip on an FFX weapon, in its own space (origin at FFX's anchor, world centimetres), from FFX's palm
    // holding it there: where that palm puts the grip, turned to the nearest square turn, as FFX builds each weapon along
    // its axes, just not the same ones.
    FTransform OnFfxWeapon(const FFFXPalm& FfxPalm);
}
