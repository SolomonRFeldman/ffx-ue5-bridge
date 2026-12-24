#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FFXPromptBar.generated.h"

class UFFXKeyPrompt;
class UHorizontalBox;
class UOverlay;
struct FFXPromptActions;

// Bot: A menu's prompts, side by side in the screen's bottom right corner.
UCLASS()
class UFFXPromptBar : public UUserWidget
{
    GENERATED_BODY()

public:
    void PlaceIn(UOverlay& Screen);
    UFFXKeyPrompt* AddPrompt(const FText& Label, const FFXPromptActions& Actions, FSimpleDelegate OnChosen);
    UFFXKeyPrompt* AddBackPrompt(FSimpleDelegate OnChosen);

    void SetShown(bool bShown);

protected:
    virtual void NativeOnInitialized() override;

private:
    UPROPERTY()
    TObjectPtr<UHorizontalBox> Line;
};
