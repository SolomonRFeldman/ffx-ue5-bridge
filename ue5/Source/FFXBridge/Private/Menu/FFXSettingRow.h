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
DECLARE_DELEGATE_OneParam(FFFXSettingActivate, int32 /* Column */);

// Bot: One setting in the plain menu: its name and value, changed with Left/Right or the arrows beside the value. A key
// binding can show a second key in a second column, which Left/Right move between; double-clicking a value activates
// it. Built from UMG's own widgets.
UCLASS()
class UFFXSettingRow : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetName(const FText& Name);

    // Bot: Without steps the arrows are hidden, keeping the value where it is.
    void SetSteppable(bool bSteppable);

    // Bot: One value, or two side by side; arrows show only beside one.
    void SetColumnCount(int32 Count);

    int32 GetSelectedColumn() const { return SelectedColumn; }

    // Bot: A value per column. An unavailable row is greyed out and skipped by navigation.
    void Refresh(TConstArrayView<FText> Values, bool bAvailable);

    FFFXSettingStep OnStep;
    FFFXSettingActivate OnActivate;

protected:
    virtual void NativeOnInitialized() override;
    virtual FNavigationReply NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply) override;
    virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
    virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;
    virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
    UFUNCTION()
    void StepBack();

    UFUNCTION()
    void StepForward();

    UWidget* Arrow(const FText& Glyph, bool bForward);
    UWidget* ValueCell();
    void SelectColumn(int32 Column);
    void ShowSelection();

    UPROPERTY()
    TObjectPtr<UBorder> Highlight;

    UPROPERTY()
    TObjectPtr<UTextBlock> NameText;

    // Bot: Parallel to ValueTexts.
    UPROPERTY()
    TArray<TObjectPtr<UBorder>> ValueCells;

    UPROPERTY()
    TArray<TObjectPtr<UTextBlock>> ValueTexts;

    UPROPERTY()
    TArray<TObjectPtr<UWidget>> Arrows;

    int32 ColumnCount = 1;
    int32 SelectedColumn = 0;
    bool bSteppable = true;
    bool bFocused = false;
};
