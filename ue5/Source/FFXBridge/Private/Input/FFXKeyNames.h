#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

// Bot: What the player calls a key: a controller's button by the name printed on the controller used last, an Xbox one's
// before any was; UE5's own name for everything else.
class FFXKeyNames
{
public:
    static FText NameOf(const FKey& Key);

    // Bot: One of FFXControllerModels, or None before any controller was used.
    static FName ControllerUsedLast();
};
