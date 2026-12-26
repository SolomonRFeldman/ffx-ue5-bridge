#pragma once

#include "CoreMinimal.h"
#include "PhotoMode/FFXPhotoMode.h"
#include "FFXPlainPhotoMode.generated.h"

class UCanvasPanel;
class UFFXMessageWindow;
class UFFXPromptBar;

// Bot: The photo mode the framework's plain pause menu opens, with its keys and what they do in the bottom right corner. It
// tells where a screenshot went, also while the keys are hidden.
UCLASS(NotBlueprintable)
class FFXBRIDGE_API UFFXPlainPhotoMode : public UFFXPhotoMode
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void OnScreenshotSaved_Implementation(const FString& Folder) override;
    virtual void ShowOverlay(bool bShown) override;

private:
    UFFXPromptBar& AddPromptBar(UCanvasPanel& Page, int32 BarsBelow);
    void AddPrompt(UFFXPromptBar& Bar, const FText& Label, const TArray<TSoftObjectPtr<UInputAction>>& Actions);

    UPROPERTY()
    TObjectPtr<UCanvasPanel> Prompts;

    UPROPERTY()
    TObjectPtr<UFFXMessageWindow> SavedMessage;
};
