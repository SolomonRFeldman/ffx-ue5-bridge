#include "ActorReplacement/FFXFfxHold.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXModelPath.h"
#include "CharacterAnimation/Motion/FFXMotionBankKey.h"
#include "CharacterAnimation/Transport/FFXActorAnimationChannel.h"
#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"

bool FFFXFfxHold::Sample(UFFXActorHub& Hub, const FFFXActorPlacementState& Weapon, double HolderScale)
{
    return Hub.SampleJointPose(Weapon.AttachedTo, Pose) && Hold(Weapon, HolderScale);
}

bool FFFXFfxHold::SampleBattleIdle(UFFXActorHub& Hub, const FFFXActorPlacementState& Weapon, double HolderScale)
{
    // Bot: Only once FFX plays from the battle bank: before, it may not be loaded, and the library keeps a failed clip
    // absent until the bank unloads, which would stall the holder's own clips.
    const uint16 Holder = Weapon.AttachedTo.ModelId;
    const FString BattleBank = FFXMotionBankKey::Battle(Holder);
    FFFXActorClipStart Playing;
    if (!Hub.TryGetClipStart(Weapon.AttachedTo, Playing) || Playing.BankKey != BattleBank) return false;

    const TSharedPtr<FFFXMotionClipLibrary> Library = Hub.GetMotionLibrary(Holder);
    const TSharedPtr<const FFFXMotionClipSampler> Idle = Library ? Library->Find(BattleBank, FFXMotionBankKey::BattleIdleClip) : nullptr;
    if (!Idle) return false;

    Idle->SampleJointPose(0, 0, 0.0f, Pose);
    return Hold(Weapon, HolderScale);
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
               Joint, *FFXModelPath::Describe(Weapon.AttachedTo.ModelId), Pose.Num());
    }
    return false;
}

FVector FFFXFfxHold::InGrip(int32 FfxJoint) const
{
    const FVector Anchor = Pose[Joint].TransformPosition(GripInJoint);
    const FVector InWeapon = Pose[Joint].GetRotation().UnrotateVector(Pose[FfxJoint].GetLocation() - Anchor) * Scale;
    return Grip.Get(FTransform::Identity).InverseTransformPositionNoScale(InWeapon);
}
