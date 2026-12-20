#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StandIns/FFXStandIn.h"
#include "FFXStandInComponent.generated.h"

// Makes its actor Blueprint a stand-in for the FFX things it lists. A Blueprint with nothing else but its root only
// claims them: FFX's own stop showing and nothing spawns.
UCLASS(ClassGroup = (FFX), DisplayName = "FFX Stand-In", meta = (BlueprintSpawnableComponent),
       hidecategories = (Activation, AssetUserData, Collision, ComponentReplication, Cooking, Navigation, Replication, Tags))
class FFXBRIDGE_API UFFXStandInComponent : public UActorComponent, public IFFXStandIn
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category = "FFX", meta = (ShowOnlyInnerProperties))
    FFFXStandInClaims Claims;

    virtual FFFXStandInClaims GetFFXClaims_Implementation() const override { return Claims; }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
