#include "Realization/FFXRealizedWeapon.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXActorPlacementComponent.h"
#include "ActorReplacement/FFXFfxWeaponGrips.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Realization/FFXRealizedMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXRealizedWeapon)

namespace
{
    // Bot: Built by ue5-tools/generate_realized_weapon_material.py.
    const TCHAR* RealizedWeaponMaterialPath = TEXT("/Game/Materials/M_FFXRealizedWeapon.M_FFXRealizedWeapon");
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
    const UFFXActorHub* Hub = World->GetSubsystem<UFFXActorHub>();
    const FFFXActorHandle FfxActor = Hub ? Hub->GetBoundActor(this) : FFFXActorHandle();
    FFFXActorPlacementState FfxPlacement;
    if (!FfxActor.IsSet() || !Hub->TryGetPlacement(FfxActor, FfxPlacement)) return FTransform::Identity;

    const TOptional<FTransform> FfxGrip = World->GetSubsystem<UFFXFfxWeaponGrips>()->Find(FfxActor);
    if (!FfxGrip) return FTransform::Identity;

    // Bot: FFX's grip is in world centimetres; the mesh sits in the grip's space, which FFX scales.
    return FTransform(FfxGrip->GetRotation(), FfxGrip->GetLocation() / FfxPlacement.Transform.GetScale3D()).Inverse();
}
