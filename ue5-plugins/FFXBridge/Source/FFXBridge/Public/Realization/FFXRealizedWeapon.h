#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FFXRealizedWeapon.generated.h"

class UFFXActorPlacementComponent;
class UFFXRealizedMeshComponent;

// FFX's own weapon, realized, for a party member a stand-in replaces where no stand-in replaces the weapon.
// FFXEffectiveReplacements spawns it; it is no stand-in Blueprint.
UCLASS(NotBlueprintable)
class FFXBRIDGE_API AFFXRealizedWeapon : public AActor
{
    GENERATED_BODY()

public:
    AFFXRealizedWeapon();

private:
    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UFFXRealizedMeshComponent> RealizedMesh;

    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UFFXActorPlacementComponent> Placement;
};
