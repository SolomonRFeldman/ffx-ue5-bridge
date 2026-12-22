#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXMenu.h"
#include "FFXPauseMenu.generated.h"

class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;
class UFFXMenuOption;
class UVerticalBox;
class UWidget;

// Bot: The framework's plain pause menu, shown when no mod claims the slot: Resume, Settings and Quit down the upper left.
// Settings opens over it; Circle there comes back here.
UCLASS()
class FFXBRIDGE_API UFFXPauseMenu : public UFFXMenu
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual UWidget* NativeGetDesiredFocusTarget() const override;
    virtual FReply NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent) override;

private:
    void AddOption(UVerticalBox& Column, const FText& Label, FSimpleDelegate OnChosen);
    void HandleSelectAction();
    void OpenSettings();
    void HandleScreenChanged(UCommonActivatableWidget* Screen);
    void Quit();

    UPROPERTY()
    TObjectPtr<UWidget> OptionsScreen;

    UPROPERTY()
    TArray<TObjectPtr<UFFXMenuOption>> Options;

    // Bot: Holds the screens the options open.
    UPROPERTY()
    TObjectPtr<UCommonActivatableWidgetStack> Screens;

    TWeakObjectPtr<UFFXMenuOption> LastChosen;
};
