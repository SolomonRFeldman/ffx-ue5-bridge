#include "Realization/FFXRealizedWeapon.h"

#include "ActorReplacement/FFXActorPlacementComponent.h"
#include "ActorReplacement/FFXPartyArmor.h"
#include "ActorReplacement/FFXPartyHolds.h"
#include "Engine/World.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "Realization/FFXRealizedMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXRealizedWeapon)

namespace
{
    // Bot: Built by ue5-tools/generate_realized_weapon_material.py.
    const TCHAR* RealizedWeaponMaterialPath = TEXT("/Game/Materials/M_FFXRealizedWeapon.M_FFXRealizedWeapon");

    // Bot: The standard a model hung on the wearer's point rests on, in the model's own space.
    FTransform StandardOnModel(EFFXModelPoint Point, uint16 WearerModelId)
    {
        if (Point == EFFXModelPoint::WeaponHand)
        {
            const FFFXPartyHold* Hold = FFXPartyHolds::Find(WearerModelId);
            return Hold ? Hold->GetGripOnWeapon() : FTransform::Identity;
        }
        if (Point == EFFXModelPoint::Armor) return FFXPartyArmor::FindStandardOnArmor(WearerModelId).Get(FTransform::Identity);
        return FTransform::Identity;
    }
}

AFFXRealizedWeapon::AFFXRealizedWeapon()
{
    PrimaryActorTick.bCanEverTick = true;

    Grip = CreateDefaultSubobject<USceneComponent>(TEXT("Grip"));
    RootComponent = Grip;
    RealizedMesh = CreateDefaultSubobject<UFFXRealizedMeshComponent>(TEXT("RealizedMesh"));
    RealizedMesh->SetupAttachment(Grip);
    Placement = CreateDefaultSubobject<UFFXActorPlacementComponent>(TEXT("Placement"));

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> RealizedWeaponMaterial(RealizedWeaponMaterialPath);
    RealizedMesh->Material = RealizedWeaponMaterial.Object;
}

void AFFXRealizedWeapon::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    RealizedMesh->SetRelativeTransform(MeshInGrip());
}

FTransform AFFXRealizedWeapon::MeshInGrip() const
{
    if (!Grip->GetAttachParent()) return FTransform::Identity;

    UWorld* World = GetWorld();
    const UFFXActorSubsystem* Actors = World->GetSubsystem<UFFXActorSubsystem>();
    const UFFXActor* FfxActor = Actors ? Actors->GetActorOf(this) : nullptr;
    FFFXActorPlacementState FfxPlacement;
    if (!FfxActor || !FfxActor->TryGetPlacement(FfxPlacement) || !FfxPlacement.AttachedTo) return FTransform::Identity;

    return StandardOnModel(FfxPlacement.AttachedToPoint, FfxPlacement.AttachedTo->GetModelId()).Inverse();
}
