#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "StandIns/FFXStandInClaims.h"
#include "FFXStandIn.generated.h"

UINTERFACE(BlueprintType, MinimalAPI)
class UFFXStandIn : public UInterface
{
    GENERATED_BODY()
};

// Bot: An actor Blueprint, or one of its components, that stands in for FFX things. FFXBridge spawns the Blueprint
// wherever FFX shows one of them and binds it to it. The FFX Stand-In component is the usual way to implement it.
class FFXBRIDGE_API IFFXStandIn
{
    GENERATED_BODY()

public:
    // What it stands in for. Read from the Blueprint's defaults when it is saved, so it can't depend on play.
    UFUNCTION(BlueprintNativeEvent, Category = "FFX")
    FFFXStandInClaims GetFFXClaims() const;
};
