#pragma once

#include "CoreMinimal.h"
#include "FFXDialogueTypes.generated.h"

// One page of something said, or of a notice such as an item gained, as the player reads it. A message with several pages is a
// line for each.
USTRUCT(BlueprintType)
struct FFFXDialogueLine
{
    GENERATED_BODY()

    // Tells this line from every other, the same words said again included. Not FFX's: it counts the lines shown since FFX started.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Number = 0;

    // Which of FFX's eight message windows shows it, as several can at once.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Window = 0;

    // In the game's language, with names filled in and without FFX's colours and button pictures. Its first line
    // is the speaker's name where FFX shows one. The options of a choice are the choice's.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Text;
};

// Options FFX lets the player choose from in a message.
USTRUCT(BlueprintType)
struct FFFXDialogueChoice
{
    GENERATED_BODY()

    // Tells this choice from every other, as a line's does.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Number = 0;

    // The message window it is in, the same as its line's.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Window = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FString> Options;

    // The option the cursor is on, or the one the player chose. The first is 0.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Cursor = 0;
};

// A voice recording, on the field or in battle.
USTRUCT(BlueprintType)
struct FFFXVoice
{
    GENERATED_BODY()

    // FFX's number for the recording.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = 0;

    // FFX's own name for it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXDialogueLineEvent, const FFFXDialogueLine&, Line);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXDialogueChoiceEvent, const FFFXDialogueChoice&, Choice);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXVoiceEvent, const FFFXVoice&, Voice);
