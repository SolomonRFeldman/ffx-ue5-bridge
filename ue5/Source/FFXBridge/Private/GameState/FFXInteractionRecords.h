#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXInteractionTypes.h"
#include "FFXInteractionRecords.generated.h"

class UFFXTableReader;

// Bot: The channels ffx.interaction and ffx.interaction.*, from the mod's InteractionRecord.cs, in FFX's units.

USTRUCT()
struct FFFXInteractionRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 InReach = INDEX_NONE;
    UPROPERTY() int32 Active = INDEX_NONE;
    UPROPERTY() uint32 Started = 0;
};

USTRUCT()
struct FFFXOfferedGearRecord
{
    GENERATED_BODY()

    UPROPERTY() FString Name;
    UPROPERTY() bool bArmor = false;
    UPROPERTY() int32 Owner = 0;
    UPROPERTY() int32 Power = 0;
    UPROPERTY() int32 CriticalBonus = 0;
    UPROPERTY() int32 AbilitySlots = 0;
    UPROPERTY() TArray<int32> Abilities;
};

USTRUCT()
struct FFFXTreasureRecord
{
    GENERATED_BODY()

    UPROPERTY() EFFXTreasureKind Kind = EFFXTreasureKind::Gil;
    UPROPERTY() int32 Id = 0;
    UPROPERTY() FString Name;
    UPROPERTY() int32 Count = 0;
    UPROPERTY() FFFXOfferedGearRecord Gear;
};

USTRUCT()
struct FFFXShopOfferRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 ItemId = 0;
    UPROPERTY() FFFXOfferedGearRecord Gear;
    UPROPERTY() int32 Price = 0;
};

USTRUCT()
struct FFFXShopRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = INDEX_NONE;
    UPROPERTY() bool bSellsGear = false;
    UPROPERTY() TArray<FFFXShopOfferRecord> Offers;
};

USTRUCT()
struct FFFXInteractableRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = INDEX_NONE;
    UPROPERTY() EFFXInteractableKind Kind = EFFXInteractableKind::Person;
    UPROPERTY() bool bOpened = false;
    UPROPERTY() TArray<FFFXTreasureRecord> Gives;
    UPROPERTY() TArray<FFFXShopRecord> Shops;
};

USTRUCT()
struct FFFXInteractablesRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXInteractableRecord> Things;
};

USTRUCT()
struct FFFXInteractablePlacesRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FVector> Places;
};

USTRUCT()
struct FFFXTreasureReceived
{
    GENERATED_BODY()

    UPROPERTY() FFFXTreasureRecord Treasure;
    UPROPERTY() bool bFromChest = false;
};

// Bot: What each record is with its details from FFX's tables.
namespace FFXInteractionRecords
{
    FFFXTreasure Describe(const FFFXTreasureRecord& Record, const UFFXTableReader& Tables);
    FFFXInteractable Describe(const FFFXInteractableRecord& Record, const UFFXTableReader& Tables);
}
