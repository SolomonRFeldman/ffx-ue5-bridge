#include "Realization/FFXRealizedHold.h"

#include "ActorReplacement/FFXPartyArmor.h"
#include "ActorReplacement/FFXPartyHolds.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"

FTransform FFXRealizedHold::StandardOnJoint(EFFXModelPoint Point, uint16 HolderModelId)
{
    // Bot: The party's right hand is on the weapon's joint, but for Rikku, whose axes are the joint's own.
    if (Point == EFFXModelPoint::WeaponHand || Point == EFFXModelPoint::RightHand)
    {
        const FFFXPartyHold* Hold = FFXPartyHolds::Find(HolderModelId);
        return Hold ? Hold->GetGripOnWeapon() : FTransform::Identity;
    }
    if (Point == EFFXModelPoint::Armor) return FFXPartyArmor::FindStandardOnArmor(HolderModelId).Get(FTransform::Identity);
    return FTransform::Identity;
}

FTransform FFXRealizedHold::ModelOnPoint(const AActor& Held)
{
    if (!Held.GetRootComponent()->GetAttachParent()) return FTransform::Identity;

    const UFFXActorSubsystem* Actors = Held.GetWorld()->GetSubsystem<UFFXActorSubsystem>();
    const UFFXActor* FfxActor = Actors ? Actors->GetActorOf(&Held) : nullptr;
    FFFXActorPlacementState Placement;
    if (!FfxActor || !FfxActor->TryGetPlacement(Placement) || !Placement.AttachedTo) return FTransform::Identity;

    return StandardOnJoint(Placement.AttachedToPoint, Placement.AttachedTo->GetModelId()).Inverse();
}
