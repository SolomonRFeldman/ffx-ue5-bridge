#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXTableTypes.h"
#include "FFXInteractionTypes.generated.h"

// Bot: Numbered as the mod's FfxInteractableKind.
UENUM(BlueprintType)
enum class EFFXInteractableKind : uint8
{
    Person,
    // Anything else to look at or use, such as a sign or a switch.
    Object,
    Chest,
    SaveSphere,
    Shop
};

// Bot: Numbered as the mod's FfxTreasureKind.
UENUM(BlueprintType)
enum class EFFXTreasureKind : uint8
{
    Gil,
    Item,
    KeyItem,
    Gear
};

// A weapon or a piece of armour the party doesn't have yet.
USTRUCT(BlueprintType)
struct FFFXOfferedGear
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    // Armour, not a weapon.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bArmor = false;

    // The one who can wear it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXCharacter Owner;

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
};

// What a chest holds or someone gives.
USTRUCT(BlueprintType)
struct FFFXTreasure
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXTreasureKind Kind = EFFXTreasureKind::Gil;

    // Empty for gil.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    // How many, or how much gil.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Count = 0;

    // Set for an item.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXItem Item;

    // FFX's own number for the key item, 0 for the other kinds.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 KeyItemId = 0;

    // Set for gear.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXOfferedGear Gear;
};

// Something a shop sells: an item, or gear in a shop of gear.
USTRUCT(BlueprintType)
struct FFFXShopOffer
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXItem Item;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXOfferedGear Gear;

    // In gil. A few shops settle their prices only as the player talks to them: until then it is what FFX asks by default.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Price = 0;
};

USTRUCT(BlueprintType)
struct FFFXShop
{
    GENERATED_BODY()

    // FFX's own number for it, among shops of gear or among those of items.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bSellsGear = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXShopOffer> Offers;
};

// Someone or something in the room the player can talk to, open or use.
USTRUCT(BlueprintType)
struct FFFXInteractable
{
    GENERATED_BODY()

    // FFX's own number for it, in this room only.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXInteractableKind Kind = EFFXInteractableKind::Person;

    // The player has had what is in Gives. A few gifts keep no count of it, and stay false.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bOpened = false;

    // What a chest holds, or what someone may give. All that its script can give, where the story picks one of several.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXTreasure> Gives;

    // The shops it opens. More than one where it sells both items and gear, or the story picks between them.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXShop> Shops;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXInteractionEvent, const FFFXInteractable&, Interactable);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXTreasureEvent, const FFFXTreasure&, Treasure, bool, bFromChest);
