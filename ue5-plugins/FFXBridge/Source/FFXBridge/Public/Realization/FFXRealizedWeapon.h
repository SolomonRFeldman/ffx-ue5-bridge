#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FFXRealizedWeapon.generated.h"

class UFFXActorPlacementComponent;
class UFFXRealizedMeshComponent;

// FFX's own weapon, realized, for a party member a stand-in replaces where no stand-in replaces the weapon.
// FFXEffectiveReplacements spawns it; it is no stand-in Blueprint. Its origin is FFX's anchor. Held on a party member's
// FFX_WeaponHand, it turns to the standard grip's axes (FFXPartyHolds), so it lies in the hand as a stand-in weapon does.
UCLASS(NotBlueprintable)
class FFXBRIDGE_API AFFXRealizedWeapon : public AActor
{
    GENERATED_BODY()

public:
    AFFXRealizedWeapon();

    virtual void Tick(float DeltaSeconds) override;

private:
    FTransform MeshInGrip() const;

    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<USceneComponent> Grip;

    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UFFXRealizedMeshComponent> RealizedMesh;

    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UFFXActorPlacementComponent> Placement;
};
