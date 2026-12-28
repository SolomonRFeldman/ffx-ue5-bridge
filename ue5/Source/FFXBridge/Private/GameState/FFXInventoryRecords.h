#pragma once

#include "CoreMinimal.h"
#include "FFXInventoryRecords.generated.h"

// Bot: The channels ffx.inventory and ffx.inventory.gear, from the mod's InventoryRecord.cs.

USTRUCT()
struct FFFXHeldItemRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = 0;
    UPROPERTY() int32 Count = 0;
};

USTRUCT()
struct FFFXInventoryRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Gil = 0;
    UPROPERTY() TArray<FFFXHeldItemRecord> Items;
    UPROPERTY() TArray<int32> KeyItems;

    int32 CountOf(int32 ItemId) const;
};

USTRUCT()
struct FFFXGearPieceRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Slot = INDEX_NONE;
    UPROPERTY() FString Name;
    UPROPERTY() bool bArmor = false;
    UPROPERTY() int32 Owner = INDEX_NONE;
    UPROPERTY() int32 WornBy = INDEX_NONE;
    UPROPERTY() int32 Power = 0;
    UPROPERTY() int32 CriticalBonus = 0;
    UPROPERTY() int32 AbilitySlots = 0;
    UPROPERTY() TArray<int32> Abilities;
    UPROPERTY() bool bCelestial = false;
    UPROPERTY() bool bBrotherhood = false;
    UPROPERTY() bool bHidden = false;

    bool IsWorn() const { return WornBy != INDEX_NONE; }

    // Bot: The same piece, though its name and abilities may have changed: customizing changes nothing else. The
    // story also makes the Brotherhood stronger where it lies (FUN_007ad640). Nobody has two of it, or two celestial weapons.
    bool IsSamePiece(const FFFXGearPieceRecord& Other) const;
};

USTRUCT()
struct FFFXGearRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXGearPieceRecord> Pieces;

    const FFFXGearPieceRecord* InSlot(int32 Slot) const;
    const FFFXGearPieceRecord* WornBy(int32 Character, bool bArmor) const;
};
