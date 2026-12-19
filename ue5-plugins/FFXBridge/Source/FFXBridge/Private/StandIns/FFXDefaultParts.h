#pragma once

#include "CoreMinimal.h"

// Bot: Every part an actor class's instances start from: its defaults, their components, and each Blueprint layer's
// component templates as this class overrides them.
namespace FFXDefaultParts
{
    void ForEach(const UClass& ActorClass, TFunctionRef<void(const UObject&)> Visit);
}
