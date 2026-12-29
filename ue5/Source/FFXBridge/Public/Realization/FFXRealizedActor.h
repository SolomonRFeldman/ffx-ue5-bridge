#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FFXRealizedActor.generated.h"

class UFFXActorPlacementComponent;
class UFFXRealizedMeshComponent;

// Bot: One of FFX's own actors shown lit by UE5, in a room with FFX Realized Actors. UFFXActorStandInSpawner spawns it for a model no
// stand-in replaces. It is where FFX puts the actor, or on the body that holds it.
UCLASS(NotBlueprintable, NotPlaceable)
class FFXBRIDGE_API AFFXRealizedActor : public AActor
{
    GENERATED_BODY()

public:
    AFFXRealizedActor();

    virtual void Tick(float DeltaSeconds) override;

    // Bot: Whether it can take over from FFX's own drawing.
    bool IsShown() const;

private:
    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UFFXRealizedMeshComponent> RealizedMesh;

    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UFFXActorPlacementComponent> Placement;
};
