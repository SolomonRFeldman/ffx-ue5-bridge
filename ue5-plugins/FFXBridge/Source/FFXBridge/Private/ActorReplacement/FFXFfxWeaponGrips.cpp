#include "ActorReplacement/FFXFfxWeaponGrips.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXGripStandard.h"
#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXPalmFit.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidSkeletonProfile.h"
#include "Effects/FFXModelPoint.h"
#include "Engine/World.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXFfxWeaponGrips)

TOptional<FTransform> UFFXFfxWeaponGrips::Find(const FFFXActorHandle& Weapon)
{
    if (const FTransform* Known = GripsByModel.Find(Weapon.ModelId)) return *Known;
    return Learn(Weapon);
}

TOptional<FTransform> UFFXFfxWeaponGrips::Learn(const FFFXActorHandle& Weapon)
{
    UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
    FFFXActorPlacementState Placement, HolderPlacement;
    if (!Hub || !Hub->TryGetPlacement(Weapon, Placement) || !Hub->TryGetPlacement(Placement.AttachedTo, HolderPlacement)) return NullOpt;
    if (Placement.AttachedToPoint != EFFXModelPoint::WeaponHand) return NullOpt;
    if (!Sampler.SampleBattleIdle(*Hub, Placement, HolderPlacement.Transform.GetScale3D().X)) return NullOpt;

    const TSharedPtr<const FFFXCharacterSource> Source = Hub->GetCharacterSource(Placement.AttachedTo.ModelId, *GetDefault<UFFXHumanoidSkeletonProfile>());
    if (!Source) return NullOpt;

    FString Error;
    const TOptional<FFFXFfxHand> Hand = FFFXFfxHand::Make(*Source, FFXGripBones::WeaponArm().Side, Error);
    if (!Hand || !Hand->FitsPose(Sampler.GetPose()))
    {
        const FString Failure = FString::Printf(TEXT("%s holds %s, but %s"), *FFXModelPath::Describe(Placement.AttachedTo.ModelId),
                                                *FFXModelPath::Describe(Weapon.ModelId), Hand ? TEXT("its pose lacks its hand's joints") : *Error);
        bool bReported = false;
        ReportedFailures.Add(Failure, &bReported);
        if (!bReported) UE_LOG(LogTemp, Error, TEXT("[weapon-grips] %s; nothing learns where its hand holds the weapon"), *Failure);
        return NullOpt;
    }
    return GripsByModel.Add(Weapon.ModelId, FFXGripStandard::OnFfxWeapon(Hand->InGrip(Sampler)));
}
