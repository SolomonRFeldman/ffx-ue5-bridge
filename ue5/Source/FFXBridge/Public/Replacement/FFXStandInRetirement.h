#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "FFXStandInRetirement.generated.h"

class AActor;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UFFXRetiringComponent : public UInterface
{
    GENERATED_BODY()
};

// Bot: A component that winds its actor down when what the actor stands in for ends, keeping the actor until it has,
// e.g. Niagara finishing its live particles. It calls FFXStandInRetirement::DestroyOnceRetired once it has.
class FFXBRIDGE_API IFFXRetiringComponent
{
    GENERATED_BODY()

public:
    virtual void BeginRetiring() = 0;
    virtual bool HasRetired() const = 0;
};

// Bot: How a replacement hub ends an actor it spawned, for an FFX actor or an FFX effect: at once, or once every
// retiring component on it has wound down.
namespace FFXStandInRetirement
{
    FFXBRIDGE_API void Retire(AActor& Actor);

    FFXBRIDGE_API void DestroyOnceRetired(AActor& Actor);
}
