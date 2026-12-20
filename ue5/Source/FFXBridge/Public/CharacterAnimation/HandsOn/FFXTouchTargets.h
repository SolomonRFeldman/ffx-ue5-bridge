#pragma once

#include "CoreMinimal.h"

// Bot: Where one of a mesh's palms goes this frame to touch the body FFX's palm touches, in the mesh's component space.
struct FFXBRIDGE_API FFFXTouchTarget
{
    // Bot: The farthest a touch moves a hand, in centimetres: enough for a stand-in of its FFX character's height and arm
    // proportions, and too little to swing the arm of one that isn't.
    static constexpr double MaxNudge = 10.0;

    // Bot: The palm's centre in the hand bone's space.
    FVector PalmInHand = FVector::ZeroVector;
    FVector PalmSpot = FVector::ZeroVector;

    // Bot: The hand bone turned so its palm faces as FFX's does.
    FQuat HandRotation = FQuat::Identity;

    // Bot: How much the arm reaches for PalmSpot: 1 while FFX's palm is on the body.
    float Alpha = 0.0f;

    // Bot: How much of the way to PalmSpot is the hand's to go: half, with the other's hand coming to meet it.
    float Share = 1.0f;
};

// Bot: An arm's bones in its mesh's component space.
struct FFXBRIDGE_API FFFXArmPose
{
    FTransform Upper;
    FTransform Lower;
    FTransform Hand;
};

// Bot: Where the arms a touch moved were before it.
struct FFXBRIDGE_API FFFXUntouchedArms
{
    TOptional<FFFXArmPose> Left;
    TOptional<FFFXArmPose> Right;
};

struct FFXBRIDGE_API FFFXTouchTargets
{
    FFFXTouchTarget Left;
    FFFXTouchTarget Right;

    bool IsTouching() const { return Left.Alpha > 0.0f || Right.Alpha > 0.0f; }
};
