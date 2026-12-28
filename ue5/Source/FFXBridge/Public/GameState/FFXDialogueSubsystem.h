#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXDialogueTypes.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "Templates/PimplPtr.h"
#include "FFXDialogueSubsystem.generated.h"

class FFFXDialogueViews;

// What FFX's message windows say, on the field and in battle: the lines shown, the choices offered in them and the voice playing.
// The title menu is the menu subsystem's.
UCLASS(MinimalAPI)
class UFFXDialogueSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // The lines FFX shows now, none when nobody talks.
    UFUNCTION(BlueprintPure, Category = "FFX|Dialogue")
    FFXBRIDGE_API const TArray<FFFXDialogueLine>& GetLines() const;

    // The choice waiting on the player. False when there is none, or when the player enters a number, as at a safe.
    UFUNCTION(BlueprintPure, Category = "FFX|Dialogue")
    FFXBRIDGE_API bool GetChoice(FFFXDialogueChoice& Choice) const;

    // The voice recording playing. False when there is none.
    UFUNCTION(BlueprintPure, Category = "FFX|Dialogue")
    FFXBRIDGE_API bool GetVoice(FFFXVoice& Voice) const;

    // FFX shows a line: a message opened, or the player turned to its next page.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Dialogue")
    FFFXDialogueLineEvent OnLineShown;

    // A line is gone: its message closed or turned to the next page, whose On Line Shown fires after this.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Dialogue")
    FFFXDialogueLineEvent OnLineClosed;

    // The player can choose now.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Dialogue")
    FFFXDialogueChoiceEvent OnChoiceOffered;

    // The player chose the option the choice's cursor is on.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Dialogue")
    FFFXDialogueChoiceEvent OnChoiceMade;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Dialogue")
    FFFXVoiceEvent OnVoiceStarted;

private:
    // Bot: What the events have told of.
    struct FTold
    {
        TArray<FFFXDialogueLine> Lines;
        int32 ChoiceNumber = 0;
        int32 MadeNumber = 0;
        int32 VoiceNumber = 0;
    };

    TPimplPtr<FFFXDialogueViews> Views;
    TOptional<FTold> Told;
};
