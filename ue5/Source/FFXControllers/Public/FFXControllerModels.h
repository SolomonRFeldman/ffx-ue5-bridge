#pragma once

#include "CoreMinimal.h"

// Bot: The hardware identifiers UE5 knows the player's controller by, one per set of button names. DefaultInput.ini lists
// them as gamepads.
namespace FFXControllerModels
{
    FFXCONTROLLERS_API extern const FName Xbox;
    FFXCONTROLLERS_API extern const FName DualShock4;
    FFXCONTROLLERS_API extern const FName DualSense;
    FFXCONTROLLERS_API extern const FName SwitchPro;
}
