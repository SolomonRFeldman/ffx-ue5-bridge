#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXMenu.h"
#include "FFXOptionsMenu.generated.h"

class UFFXMenuOption;
class UVerticalBox;
class UWidget;

// Bot: A plain menu of options down the upper left, chosen with Cross or the mouse. It opens on its first option, and
// comes back to the last one chosen.
UCLASS(Abstract)
class FFXBRIDGE_API UFFXOptionsMenu : public UFFXMenu
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual UWidget* NativeGetDesiredFocusTarget() const override;
    virtual FReply NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent) override;

    void AddHeading(const FText& Heading);
    void AddOption(const FText& Label, FSimpleDelegate OnChosen);

    UPROPERTY()
    TObjectPtr<UWidget> OptionsScreen;

private:
    void HandleSelectAction();

    UPROPERTY()
    TObjectPtr<UVerticalBox> Column;

    UPROPERTY()
    TArray<TObjectPtr<UFFXMenuOption>> Options;

    TWeakObjectPtr<UFFXMenuOption> LastChosen;
};
