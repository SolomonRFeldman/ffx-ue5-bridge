#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FFXRealizedActor.generated.h"

class UFFXActorPlacementComponent;
class UFFXRealizedMeshComponent;

// Bot: One of FFX's own actors shown lit by UE5, in a room with FFX Realized Actors. UFFXActorStandInSpawner spawns it for a model no
// stand-in replaces. It stays exactly where FFX puts the actor, so FFX's effects on it line up.
UCLASS(NotBlueprintable, NotPlaceable)
class FFXBRIDGE_API AFFXRealizedActor : public AActor
{
    GENERATED_BODY()

public:
    AFFXRealizedActor();

    // Bot: Whether it can take over from FFX's own drawing.
    bool IsShown() const;

private:
    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UFFXRealizedMeshComponent> RealizedMesh;

    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UFFXActorPlacementComponent> Placement;
};
