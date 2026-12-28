#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXTableTypes.h"
#include "FFXInventoryTypes.generated.h"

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

// A weapon or a piece of armour the party has.
USTRUCT(BlueprintType)
struct FFFXGear
{
    GENERATED_BODY()

    // Its place among the party's gear, which it keeps for as long as they have it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Slot = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    // Armour, not a weapon.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bArmor = false;

    // The one who can wear it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXCharacter Owner;

    // Its owner wears it now.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bEquipped = false;

    // FFX's own number for the strength of its attack, not the damage it does.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Power = 0;

    // What it adds to the chance of a critical hit, in percent.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 CriticalBonus = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXGearAbility> Abilities;

    // How many abilities it has room for, those it has included.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 AbilitySlots = 0;

    // One of the seven celestial weapons.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bCelestial = false;

    // Tidus's Brotherhood.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bBrotherhood = false;

    // FFX's menus don't show it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHidden = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FFFXItemCountEvent, const FFFXItem&, Item, int32, Count, int32, PreviousCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXKeyItemEvent, const FFFXKeyItem&, KeyItem);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXGilEvent, int32, Gil, int32, PreviousGil);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXGearEvent, const FFFXGear&, Gear);
