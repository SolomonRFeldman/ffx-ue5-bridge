#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FFXWindComponent.generated.h"

class UWindDirectionalSourceComponent;

// Makes its actor's Wind Directional Source blow as FFX's wind does, from the level subsystem. Wind belongs to a room's
// lighting, so a level that lights its room keeps FFX's wind by placing an FFX Wind Source, or adding this to its own.
UCLASS(ClassGroup = (FFX), DisplayName = "FFX Wind", meta = (BlueprintSpawnableComponent),
       hidecategories = (Activation, AssetUserData, Collision, ComponentReplication, Cooking, Navigation, Replication, Tags))
class FFXBRIDGE_API UFFXWindComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFFXWindComponent();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UWindDirectionalSourceComponent> Source;
};
