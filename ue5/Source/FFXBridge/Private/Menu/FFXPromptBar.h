#pragma once

#include "CoreMinimal.h"
#include "Art/FFXTextStyle.h"
#include "Blueprint/UserWidget.h"
#include "FFXPromptBar.generated.h"

class UCanvasPanel;
class UFFXKeyPrompt;
class UHorizontalBox;
struct FFXPromptActions;
struct FFXPromptKeys;

// Bot: A menu's prompts, side by side in the bottom right corner of the frame FFX's background has.
UCLASS()
class UFFXPromptBar : public UUserWidget
{
    GENERATED_BODY()

public:
    // Bot: For the prompts added after it.
    void SetTextStyle(const FFXTextStyle& InStyle) { Style = InStyle; }

    // Bot: Bars above the first count up from it.
    void PlaceIn(UCanvasPanel& Page, int32 BarsBelow = 0);
    UFFXKeyPrompt* AddPrompt(const FText& Label, const FFXPromptActions& Actions, FSimpleDelegate OnChosen);
    UFFXKeyPrompt* AddPrompt(const FText& Label, const FFXPromptKeys& Keys);
    UFFXKeyPrompt* AddBackPrompt(FSimpleDelegate OnChosen);

    void SetShown(bool bShown);

protected:
    virtual void NativeOnInitialized() override;

private:
    UFFXKeyPrompt* AddLabelled(const FText& Label);

    FFXTextStyle Style = FFXTextStyle::List();

    UPROPERTY()
    TObjectPtr<UHorizontalBox> Line;
};
