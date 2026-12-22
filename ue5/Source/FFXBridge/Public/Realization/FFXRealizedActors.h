#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FFXRealizedActors.generated.h"

class UFFXRoomReplacementComponent;

// Lights FFX's own actors in this room with the room's UE5 lights: everyone and everything no stand-in replaces, each
// where FFX has it. Place one in the room's level. A battle map is a room of its own and needs its own.
UCLASS(ClassGroup = (FFX), DisplayName = "FFX Realized Actors", NotBlueprintable)
class FFXBRIDGE_API AFFXRealizedActors : public AActor
{
    GENERATED_BODY()

public:
    AFFXRealizedActors();

    // The FFX models that keep FFX's own look here, e.g. chr/mon/m016.
    UPROPERTY(EditAnywhere, Category = "FFX", DisplayName = "Leave to FFX")
    TArray<FString> LeaveToFFX;

private:
    // Bot: Out of the Details panel, where its fields could be edited.
    UPROPERTY()
    TObjectPtr<UFFXRoomReplacementComponent> Replacement;
};
