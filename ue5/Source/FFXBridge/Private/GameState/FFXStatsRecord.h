#pragma once

#include "CoreMinimal.h"
#include "FFXStatsRecord.generated.h"

// Bot: Someone's stats as FFX sends them, the mod's StatsRecord.
USTRUCT()
struct FFFXStatsRecord
{
    GENERATED_BODY()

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
