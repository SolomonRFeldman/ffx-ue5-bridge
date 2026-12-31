#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXPartyTypes.h"
#include "FFXPartyRecords.generated.h"

// Bot: The channels ffx.party, ffx.party.abilities and ffx.party.models, from the mod's PartyRecord.cs.

USTRUCT()
struct FFFXStatsRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 MaxHp = 0;
    UPROPERTY() int32 MaxMp = 0;
    UPROPERTY() int32 Strength = 0;
    UPROPERTY() int32 Defense = 0;
    UPROPERTY() int32 Magic = 0;
    UPROPERTY() int32 MagicDefense = 0;
    UPROPERTY() int32 Agility = 0;
    UPROPERTY() int32 Luck = 0;
    UPROPERTY() int32 Evasion = 0;
    UPROPERTY() int32 Accuracy = 0;

    bool operator==(const FFFXStatsRecord&) const = default;
};

USTRUCT()
struct FFFXMemberRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = INDEX_NONE;
    UPROPERTY() bool bInParty = false;
    UPROPERTY() int32 Hp = 0;
    UPROPERTY() int32 Mp = 0;
    UPROPERTY() FFFXStatsRecord Stats;
    UPROPERTY() int32 OverdriveCharge = 0;
    UPROPERTY() int32 FullOverdriveCharge = 0;
    UPROPERTY() EFFXOverdriveMode OverdriveMode = EFFXOverdriveMode::Stoic;
    UPROPERTY() int32 Ap = 0;
    UPROPERTY() int32 SphereLevels = 0;
    UPROPERTY() int32 SphereLevelsSpent = 0;
    UPROPERTY() int32 Kills = 0;
};

USTRUCT()
struct FFFXPartyRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<int32> FrontLine;
    UPROPERTY() TArray<int32> Reserves;
    // Bot: By their ids.
    UPROPERTY() TArray<FFFXMemberRecord> Characters;
};

USTRUCT()
struct FFFXLearnedRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = INDEX_NONE;
    UPROPERTY() TArray<int32> Commands;
    UPROPERTY() TArray<EFFXOverdriveMode> OverdriveModes;
};

USTRUCT()
struct FFFXAbilitiesRecord
{
    GENERATED_BODY()

    // Bot: By their ids.
    UPROPERTY() TArray<FFFXLearnedRecord> Characters;
};

USTRUCT()
struct FFFXMemberModelsRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = INDEX_NONE;
    UPROPERTY() TArray<int32> Models;
};

USTRUCT()
struct FFFXModelsRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXMemberModelsRecord> Characters;
};
