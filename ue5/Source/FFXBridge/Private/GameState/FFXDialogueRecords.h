#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXDialogueTypes.h"
#include "FFXDialogueRecords.generated.h"

// Bot: The channels ffx.dialogue and ffx.dialogue.voice, from the mod's DialogueRecord.cs.

// Bot: Choice is the one the player is making and Made the last they made, numbered 0 for none.
USTRUCT()
struct FFFXDialogueRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXDialogueLine> Lines;
    UPROPERTY() FFFXDialogueChoice Choice;
    UPROPERTY() FFFXDialogueChoice Made;
};

USTRUCT()
struct FFFXVoiceRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Number = 0;
    UPROPERTY() bool bPlaying = false;
    UPROPERTY() int32 Id = 0;
    UPROPERTY() FString Name;
};
