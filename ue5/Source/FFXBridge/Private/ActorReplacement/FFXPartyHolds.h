#pragma once

#include "CoreMinimal.h"

// Bot: How a party member's hand takes the weapon FFX hangs on its model point 14.
enum class EFFXHoldStyle : uint8
{
    // Bot: The shaft runs through the closed fist: Tidus, Yuna, Auron, Kimahri.
    Fist,
    // Bot: The weapon rests on the open palm: Wakka's ball.
    Palm,
    // Bot: The hand carries a prop beside the wrist: Lulu's doll.
    Carried,
    // Bot: The weapon is worn along the arm, its point 14 the shoulder: Rikku's claws.
    Worn,
};

// Bot: One party member's hold: its style, and how FFX builds that member's weapon models on point 14's joint.
struct FFFXPartyHold
{
    EFFXHoldStyle Style = EFFXHoldStyle::Fist;

    // Bot: The standard grip's axes (FFXGripStandard) in the joint's space. Every weapon model of one party member
    // shares them, so a weapon made for the standard lies along FFX's.
    FQuat GripInWeaponJoint = FQuat::Identity;

    // Bot: The grip on FFX's right palm, where its clips leave what they don't move: a fist's weapon origin, in the palm's
    // frame (FFFXPalm) and palm lengths. FFX's clips move the origin off it only to slide or throw the weapon.
    TOptional<FVector> GripOnFfxPalm;

    // Bot: The standard grip on FFX's weapon, in its own space: FFX's origin, the party member's axes.
    FTransform GetGripOnWeapon() const { return FTransform(GripInWeaponJoint); }
};

// Bot: The holds of FFX's seven party members, by the model id of their field or close-up model; null for any other model.
namespace FFXPartyHolds
{
    const FFFXPartyHold* Find(uint16 HolderModelId);
}
