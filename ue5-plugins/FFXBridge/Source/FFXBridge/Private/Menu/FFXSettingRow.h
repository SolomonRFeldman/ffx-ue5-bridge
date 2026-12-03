#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "FFXSettingRow.generated.h"

class UBorder;
class UTextBlock;

// Bot: A row's arrow, for the mouse only; keys and the gamepad change the row itself, which keeps focus.
UCLASS()
class UFFXSettingArrow : public UButton
{
    GENERATED_BODY()

public:
    UFFXSettingArrow() { InitIsFocusable(false); }
};

DECLARE_DELEGATE_OneParam(FFFXSettingStep, int32 /* Direction */);

// Bot: One setting in the plain menu: its name and value, changed with Left/Right or the arrows beside the value, and
// Accept steps a choice forward. Built from UMG's own widgets.
UCLASS()
class UFFXSettingRow : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetName(const FText& Name);
    void SetStepsOnAccept(bool bInStepsOnAccept) { bStepsOnAccept = bInStepsOnAccept; }

    // Bot: An unavailable row is greyed out and skipped by navigation.
    void Refresh(const FText& Value, bool bAvailable);

    FFFXSettingStep OnStep;

protected:
    virtual void NativeOnInitialized() override;
    virtual FNavigationReply NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply) override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
    virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;

private:
    UFUNCTION()
    void StepBack();

    UFUNCTION()
    void StepForward();

    UWidget* Arrow(const FText& Glyph, bool bForward);

    UPROPERTY()
    TObjectPtr<UBorder> Highlight;

    UPROPERTY()
    TObjectPtr<UTextBlock> NameText;

    UPROPERTY()
    TObjectPtr<UTextBlock> ValueText;

    bool bStepsOnAccept = false;
};
