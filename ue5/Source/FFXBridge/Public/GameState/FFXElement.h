#pragma once

#include "CoreMinimal.h"
#include "FFXElement.generated.h"

// Bot: One of FFX's elements, with the bit FFX keeps it as (ChrRam elem_wpn).
UENUM(BlueprintType, meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EFFXElement : uint8
{
    None    = 0 UMETA(Hidden),
    Fire    = 1 << 0,
    Ice     = 1 << 1,
    Thunder = 1 << 2,
    Water   = 1 << 3,
    Holy    = 1 << 4,
};
ENUM_CLASS_FLAGS(EFFXElement);
