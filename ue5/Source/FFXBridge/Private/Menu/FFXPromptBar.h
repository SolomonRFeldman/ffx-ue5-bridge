#pragma once

#include "CoreMinimal.h"
#include "Art/FFXTextStyle.h"
#include "Blueprint/UserWidget.h"
#include "FFXPromptBar.generated.h"

class UCanvasPanel;
class UFFXKeyPrompt;
class UHorizontalBox;
struct FFXPromptActions;

// Bot: A menu's prompts, side by side in the bottom right corner of the frame FFX's background has.
UCLASS()
class UFFXPromptBar : public UUserWidget
{
    GENERATED_BODY()

public:
    // Bot: For the prompts added after it.
    void SetTextStyle(const FFXTextStyle& InStyle) { Style = InStyle; }

    void PlaceIn(UCanvasPanel& Page);
    UFFXKeyPrompt* AddPrompt(const FText& Label, const FFXPromptActions& Actions, FSimpleDelegate OnChosen);
    UFFXKeyPrompt* AddBackPrompt(FSimpleDelegate OnChosen);

    void SetShown(bool bShown);

protected:
    virtual void NativeOnInitialized() override;

private:
    FFXTextStyle Style = FFXTextStyle::List();

    UPROPERTY()
    TObjectPtr<UHorizontalBox> Line;
};
