#include "ActorReplacement/FFXFfxHold.h"

#include "ActorReplacement/FFXActorPoses.h"
#include "GameState/FFXActor.h"

bool FFFXFfxHold::Sample(UFFXActorPoses& Poses, const FFFXActorPlacementState& Weapon, double HolderScale)
{
    return Poses.SampleJointPose(*Weapon.AttachedTo, Pose) && Hold(Weapon, HolderScale);
}

bool FFFXFfxHold::Hold(const FFFXActorPlacementState& Weapon, double HolderScale)
{
    Joint = Weapon.AttachedToJoint;
    GripInJoint = Weapon.AttachedOffset;
    Scale = HolderScale;
    if (Pose.IsValidIndex(Joint)) return true;

    if (ReportedJoint != Joint)
    {
        ReportedJoint = Joint;
        UE_LOG(LogTemp, Error, TEXT("[weapon-hold] FFX holds a weapon at joint %d of %s, which has %d; its hands don't take it"),
               Joint, *Weapon.AttachedTo->GetModel(), Pose.Num());
    }
    return false;
}

FVector FFFXFfxHold::InGrip(int32 FfxJoint) const
{
    const FVector Anchor = Pose[Joint].TransformPosition(GripInJoint);
    const FVector InWeapon = Pose[Joint].GetRotation().UnrotateVector(Pose[FfxJoint].GetLocation() - Anchor) * Scale;
    return Grip.Get(FTransform::Identity).InverseTransformPositionNoScale(InWeapon);
}
