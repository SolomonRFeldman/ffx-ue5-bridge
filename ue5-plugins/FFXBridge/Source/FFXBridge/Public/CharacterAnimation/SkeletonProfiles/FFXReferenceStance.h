#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "FFXReferenceStance.generated.h"

// The stance of the FFX model a retargeter was tuned on, as its skeleton profile measures it. Baked offline, so the
// model needn't be loaded to conform others to it; only the profile knows what the measurement holds.
USTRUCT()
struct FFXBRIDGE_API FFFXReferenceStance
{
    GENERATED_BODY()

    UPROPERTY()
    FName Model;

    UPROPERTY()
    FInstancedStruct Measurement;

    bool IsSet() const { return !Model.IsNone(); }
};
