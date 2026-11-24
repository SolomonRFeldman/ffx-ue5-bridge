#include "Realization/FFXRealizedWeapon.h"

#include "ActorReplacement/FFXActorPlacementComponent.h"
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
    RealizedMesh = CreateDefaultSubobject<UFFXRealizedMeshComponent>(TEXT("RealizedMesh"));
    RootComponent = RealizedMesh;
    Placement = CreateDefaultSubobject<UFFXActorPlacementComponent>(TEXT("Placement"));

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> RealizedWeaponMaterial(RealizedWeaponMaterialPath);
    RealizedMesh->Material = RealizedWeaponMaterial.Object;
}
