#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXMenu.h"
#include "FFXOptionsMenu.generated.h"

class UCanvasPanel;
class UFFXMenuOption;
class UVerticalBox;
class UWidget;

// Bot: A plain menu of options, down the upper left unless a subclass places them elsewhere, chosen with Cross or the
// mouse. It opens on its first option or the one StartOn names, and comes back to the last one chosen.
UCLASS(Abstract)
class FFXBRIDGE_API UFFXOptionsMenu : public UFFXMenu
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual UWidget* NativeGetDesiredFocusTarget() const override;
    virtual FReply NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent) override;

    virtual UWidget* BuildScreen();
    virtual void PlaceOption(UFFXMenuOption& Option);
    virtual void HandleSelectAction();

    UFFXMenuOption* AddOption(const FText& Label, FSimpleDelegate OnChosen);

    // Bot: The option it opens on next, rather than the last one chosen.
    void StartOn(UFFXMenuOption& Option);

    // Bot: Brings the options in one after another, as FFX's main menu does its characters.
    void SlideOptionsIn();

    UPROPERTY()
    TObjectPtr<UWidget> OptionsScreen;

    // Bot: What OptionsScreen shows, 2560x1440 fitted to the screen.
    UPROPERTY()
    TObjectPtr<UCanvasPanel> Page;

private:
    UFFXMenuOption* FocusedOption() const;

    UPROPERTY()
    TObjectPtr<UVerticalBox> Column;

    UPROPERTY()
    TArray<TObjectPtr<UFFXMenuOption>> Options;

    TWeakObjectPtr<UFFXMenuOption> LastChosen;
};
