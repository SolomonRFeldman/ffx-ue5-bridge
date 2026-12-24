#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "FFXSettingRow.generated.h"

class UBorder;
class UFFXKeyGlyph;
class UTextBlock;

// Bot: A row's arrow, for the mouse only; keys and the gamepad change the row itself, which keeps focus.
UCLASS()
class UFFXSettingArrow : public UButton
{
    GENERATED_BODY()

public:
    UFFXSettingArrow() { InitIsFocusable(false); }
};

// Bot: A row's slider, for the mouse only, as the arrows are. It moves by whole steps.
UCLASS()
class UFFXSettingSlider : public USlider
{
    GENERATED_BODY()

public:
    UFFXSettingSlider()
    {
        IsFocusable = false;
        MouseUsesStep = true;
    }
};

// Bot: What a column shows: a key as FFX draws it when there is one, else the text.
struct FFXSettingRowValue
{
    FText Text;
    FKey Key;
};

DECLARE_DELEGATE_OneParam(FFFXSettingSlide, double /* Number */);
DECLARE_DELEGATE_OneParam(FFFXSettingStep, int32 /* Direction */);
DECLARE_DELEGATE_OneParam(FFFXSettingActivate, int32 /* Column */);

// Bot: One setting in the plain menu: its name and value, changed with Left/Right or the arrows beside the value. A
// number shows as a slider between the arrows, with the number right of them. A key binding can show a second key in a
// second column, which Left/Right move between; double-clicking a value activates it. Built from UMG's own widgets.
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

    void SetSlider(double Min, double Max, double Step);

    // Bot: Where the slider stands; Refresh sets its text.
    void SetNumber(double Number);

    int32 GetSelectedColumn() const { return SelectedColumn; }

    // Bot: A value per column. An unavailable row is greyed out and skipped by navigation.
    void Refresh(TConstArrayView<FFXSettingRowValue> Values, bool bAvailable);

    FFFXSettingStep OnStep;
    FFFXSettingSlide OnSlide;
    FFFXSettingActivate OnActivate;
    FSimpleDelegate OnFocused;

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

    UFUNCTION()
    void Slide(float Number);

    UWidget* Arrow(const FText& Glyph, bool bForward);
    UWidget* ValueCell();
    UWidget* SliderBox();
    UWidget* NumberCell();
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

    // Bot: Parallel to ValueTexts.
    UPROPERTY()
    TArray<TObjectPtr<UFFXKeyGlyph>> ValueGlyphs;

    UPROPERTY()
    TArray<TObjectPtr<UWidget>> Arrows;

    UPROPERTY()
    TObjectPtr<UFFXSettingSlider> Slider;

    UPROPERTY()
    TObjectPtr<UTextBlock> NumberText;

    int32 ColumnCount = 1;
    int32 SelectedColumn = 0;
    bool bSteppable = true;
    bool bSlider = false;
    bool bPlacingSlider = false;
    bool bFocused = false;
};
