#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXModelPoint.h"
#include "UObject/Object.h"
#include "FFXActorPoint.generated.h"

class UFFXActor;

// A point of an FFX actor's model, such as Auron's head or Yuna's weapon hand, or a bare spot that is on no actor. It always is that
// same point, and follows it as the actor moves. Ask an actor again for what it looks at or is held by now.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, meta = (DisplayName = "FFX Actor Point", DontUseGenericSpawnObject = "true"))
class UFFXActorPoint final : public UObject
{
    GENERATED_BODY()

public:
    // The actor it is on. None for a bare spot.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API UFFXActor* GetActor() const;

    // Which point of that actor's model it is. False for a bare spot.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor", meta = (DisplayName = "Get Point"))
    FFXBRIDGE_API bool TryGetPoint(EFFXModelPoint& Point) const;

    // Where it is now: that point on the stand-in that replaces the actor, where that has it, else on FFX's model.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API FVector GetLocation() const;

    // Bot: An actor's own. Known, where it is the same point, else a new one.
    static UFFXActorPoint* OnActor(UFFXActorPoint* Known, UObject& Outer, UFFXActor& InActor, EFFXModelPoint InPoint);
    static UFFXActorPoint* AtSpot(UFFXActorPoint* Known, UObject& Outer, const FVector& InSpot);

private:
    UPROPERTY(Transient)
    TObjectPtr<UFFXActor> Actor;
    EFFXModelPoint Point = EFFXModelPoint::Root;
    FVector Spot = FVector::ZeroVector;
};
