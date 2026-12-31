#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXTableTypes.h"
#include "FFXInventoryTypes.generated.h"

class UFFXGear;

// An item the party carries, and how many.
USTRUCT(BlueprintType)
struct FFFXHeldItem
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXItem Item;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Count = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FFFXItemCountEvent, const FFFXItem&, Item, int32, Count, int32, PreviousCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXKeyItemEvent, const FFFXKeyItem&, KeyItem);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXGilEvent, int32, Gil, int32, PreviousGil);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXGearEvent, UFFXGear*, Gear);
