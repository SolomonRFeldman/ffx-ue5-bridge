#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXStatsRecord.h"
#include "GameState/FFXTableTypes.h"
#include "FFXTableRecords.generated.h"

// Bot: The channels ffx.tables.*, from the mod's TableRows.cs.

USTRUCT()
struct FFFXStatusEffectRecord
{
    GENERATED_BODY()

    UPROPERTY() EFFXStatus Status = EFFXStatus::Death;
    UPROPERTY() int32 Chance = 0;
    UPROPERTY() int32 Turns = 0;
};

USTRUCT()
struct FFFXActionEffectRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Power = 0;
    UPROPERTY() int32 HitCount = 0;
    UPROPERTY() TArray<EFFXElement> Elements;
    UPROPERTY() bool bPhysical = false;
    UPROPERTY() bool bMagical = false;
    UPROPERTY() bool bHeals = false;
    UPROPERTY() bool bRemovesStatuses = false;
    UPROPERTY() TArray<FFFXStatusEffectRecord> Statuses;
};

USTRUCT()
struct FFFXCommandRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = 0;
    UPROPERTY() FString Name;
    UPROPERTY() FString Description;
    UPROPERTY() EFFXCommandKind Kind = EFFXCommandKind::None;
    UPROPERTY() int32 MpCost = 0;
    UPROPERTY() int32 OverdriveCost = 0;
    UPROPERTY() FFFXActionEffectRecord Effect;
};

USTRUCT()
struct FFFXItemRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = 0;
    UPROPERTY() FString Name;
    UPROPERTY() FString Description;
    UPROPERTY() bool bUsableInBattle = false;
    UPROPERTY() bool bUsableOutsideBattle = false;
    UPROPERTY() FFFXActionEffectRecord Effect;
};

USTRUCT()
struct FFFXKeyItemRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = 0;
    UPROPERTY() FString Name;
    UPROPERTY() FString Description;
};

USTRUCT()
struct FFFXGearAbilityRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = 0;
    UPROPERTY() FString Name;
    UPROPERTY() FString Description;
    UPROPERTY() bool bSos = false;
    UPROPERTY() TArray<EFFXElement> StrikeElements;
    UPROPERTY() TArray<EFFXElement> AbsorbedElements;
    UPROPERTY() TArray<EFFXElement> NullifiedElements;
    UPROPERTY() TArray<EFFXElement> HalvedElements;
    UPROPERTY() TArray<EFFXElement> WeakToElements;
    UPROPERTY() TArray<FFFXStatusEffectRecord> InflictedStatuses;
    UPROPERTY() TArray<FFFXStatusEffectRecord> ResistedStatuses;
    UPROPERTY() TArray<EFFXStatus> AutoStatuses;
    UPROPERTY() int32 StatIncrease = 0;
    UPROPERTY() TArray<EFFXStat> IncreasedStats;
    UPROPERTY() TArray<EFFXGearTrait> Traits;
};

USTRUCT()
struct FFFXMonsterRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = 0;
    UPROPERTY() FString Name;
    UPROPERTY() FString SensorText;
    UPROPERTY() FString ScanText;
    UPROPERTY() int32 Hp = 0;
    UPROPERTY() int32 Mp = 0;
    UPROPERTY() int32 OverkillDamage = 0;
    UPROPERTY() FFFXStatsRecord Stats;
    UPROPERTY() TArray<EFFXElement> AbsorbedElements;
    UPROPERTY() TArray<EFFXElement> NullifiedElements;
    UPROPERTY() TArray<EFFXElement> HalvedElements;
    UPROPERTY() TArray<EFFXElement> WeakToElements;
    UPROPERTY() TArray<FFFXStatusEffectRecord> ResistedStatuses;
    UPROPERTY() TArray<EFFXStatus> AutoStatuses;
};

USTRUCT()
struct FFFXCharacterRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = 0;
    UPROPERTY() FString Name;
    UPROPERTY() FString OverdriveName;
};

USTRUCT()
struct FFFXCommandTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXCommandRecord> Rows;
};

USTRUCT()
struct FFFXItemTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXItemRecord> Rows;
};

USTRUCT()
struct FFFXKeyItemTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXKeyItemRecord> Rows;
};

USTRUCT()
struct FFFXGearAbilityTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXGearAbilityRecord> Rows;
};

USTRUCT()
struct FFFXMonsterTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXMonsterRecord> Rows;
};

USTRUCT()
struct FFFXCharacterTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXCharacterRecord> Rows;
};
