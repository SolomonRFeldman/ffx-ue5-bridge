#pragma once

#include "CoreMinimal.h"
#include "FFXPlayerRecords.generated.h"

// Bot: The channel ffx.player, from the mod's PlayerRecord.cs. ActorSlot is -1 for none.
USTRUCT()
struct FFFXPlayerRecord
{
    GENERATED_BODY()

    UPROPERTY() bool bHeldByScript = false;
    UPROPERTY() bool bInBattle = false;
    UPROPERTY() int32 ActorSlot = INDEX_NONE;
};
