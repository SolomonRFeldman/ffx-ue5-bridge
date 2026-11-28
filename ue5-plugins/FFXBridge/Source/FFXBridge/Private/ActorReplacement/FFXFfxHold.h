#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"

class UFFXActorHub;

// Bot: How FFX's clip holds a weapon this frame: the holder's pose and, in it, the joint FFX holds the weapon rigidly on,
// which the clips move in the hand. All from the one pose the holder's replacement shows, so nothing here comes from
// another moment than its hands. The weapon's grip space is FFX's weapon space, its origin FFX's anchor, until SetGrip
// moves it to the standard grip (FFXGripStandard).
class FFFXFfxHold
{
public:
    // Bot: False for a gone holder or, logged once, one whose model lacks the joint.
    bool Sample(UFFXActorHub& Hub, const FFFXActorPlacementState& Weapon, double HolderScale);

    // Bot: As Sample, but the holder posed at the first frame of its battle idle clip, whatever it plays now.
    bool SampleBattleIdle(UFFXActorHub& Hub, const FFFXActorPlacementState& Weapon, double HolderScale);

    // Bot: The standard grip in FFX's weapon space, in world centimetres.
    void SetGrip(const FTransform& GripInFfxWeapon) { Grip = GripInFfxWeapon; }
    const TOptional<FTransform>& GetGrip() const { return Grip; }

    const TArray<FTransform>& GetPose() const { return Pose; }
    // Bot: The weapon's grip rotation, in FFX's holder's space.
    FQuat GetRotation() const { return Pose[Joint].GetRotation() * Grip.Get(FTransform::Identity).GetRotation(); }
    // Bot: Where a joint of the holder is in the weapon's grip space, in world centimetres.
    FVector InGrip(int32 FfxJoint) const;

private:
    bool Hold(const FFFXActorPlacementState& Weapon, double HolderScale);

    TArray<FTransform> Pose;
    TOptional<FTransform> Grip;
    int32 Joint = INDEX_NONE;
    FVector GripInJoint = FVector::ZeroVector;
    double Scale = 1.0;
    int32 ReportedJoint = INDEX_NONE;
};
