#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXOptionsMenu.h"
#include "FFXPauseMenu.generated.h"

class FFXMenuPainter;
class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;
class UFFXPromptBar;

// Bot: The framework's plain pause menu, shown when no mod claims the slot: Resume, Photo Mode, Settings and Quit down the
// upper left,
// looking like FFX's title screen over the game, which it blurs and darkens.
// Photo Mode, Settings and Quit's confirmation open over it; leaving them comes back here.
UCLASS()
class FFXBRIDGE_API UFFXPauseMenu : public UFFXOptionsMenu
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeOnActivated() override;
    virtual UWidget* BuildScreen() override;
    virtual void HandlePauseAction() override;
    virtual bool NativeOnHandleBackAction() override;

private:
    void DrawBackdrop(FFXMenuPainter& Painter) const;
    void OpenPhotoMode();
    void OpenSettings();
    void AskToQuit();
    void Quit();
    void HandleScreenChanged(UCommonActivatableWidget* Screen);

    double OpenedAt = 0.0;

    // Bot: Holds the screens the options open.
    UPROPERTY()
    TObjectPtr<UCommonActivatableWidgetStack> Screens;

    UPROPERTY()
    TObjectPtr<UFFXPromptBar> Prompts;
};
