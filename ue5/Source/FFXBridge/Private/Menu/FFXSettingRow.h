#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Slider.h"
#include "Menu/FFXPlainButton.h"
#include "FFXSettingRow.generated.h"

class UCanvasPanel;
class UFFXKeyGlyph;
class UFFXMenuArt;
class FFXMenuPainter;
struct FFXTextStyle;

// Bot: A row's slider, for the mouse only: keys and the gamepad change the row itself, which keeps focus. It moves by
// whole steps, and draws nothing: the row does.
UCLASS()
class UFFXSettingSlider : public USlider
{
    GENERATED_BODY()

public:
    UFFXSettingSlider();
};

// Bot: What a column shows: a key as FFX draws it when there is one, else the text.
struct FFXSettingRowValue
{
    FText Text;
    FKey Key;
    bool bAwaitsKey = false;
};

DECLARE_DELEGATE_OneParam(FFFXSettingSlide, double /* Number */);
DECLARE_DELEGATE_OneParam(FFFXSettingStep, int32 /* Direction */);
DECLARE_DELEGATE_OneParam(FFFXSettingActivate, int32 /* Column */);

// Bot: One setting, drawn as a row of FFX's item list with FFX's cursor on it while focused: its name and value, changed
// with Left/Right or the arrows beside the value. A number shows as a slider, with the number on a disc right of it and its
// unit beside that. A key
// binding can show a second key in a second column, which Left/Right move between, FFX's gold square around the selected
// one; double-clicking a value activates it.
UCLASS()
class UFFXSettingRow : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetName(const FText& Name);

    // Bot: From one row's top to the next's.
    static constexpr float Pitch = 102.67f;

    // Bot: The middle of each key column.
    static float KeyColumnX(int32 Column, int32 Count);

    // Bot: One key, or two side by side, in place of a value with arrows beside it.
    void ShowKeys(int32 Count);

    void SetSlider(double Min, double Max, double Step, const FText& Units);

    // Bot: Where the slider stands; Refresh sets its text.
    void SetNumber(double Number);

    int32 GetSelectedColumn() const { return SelectedColumn; }

    // Bot: A value per column. An unavailable row is greyed out, and takes focus but no change.
    void Refresh(TConstArrayView<FFXSettingRowValue> Values, bool bNowAvailable);

    // Bot: Off while its list unfolds, as in FFX.
    void SetCursorShown(bool bShown) { bCursorShown = bShown; }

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

    // Bot: Only what the row can't draw itself is a widget: what the mouse uses, and the keys, which name themselves where FFX
    // has no picture.
    void Draw(FFXMenuPainter& Painter) const;
    UFFXPlainButton* AddArrow(float Middle);
    bool IsKey() const { return !KeyGlyphs.IsEmpty(); }
    void SelectColumn(int32 Column);
    void PaintSlider(FFXMenuPainter& Painter, const FFXTextStyle& Style, FColor Tint) const;
    void PaintKeys(FFXMenuPainter& Painter, const FFXTextStyle& Style) const;
    // Bot: What a key column takes up: FFX's square, or more for a key shown as text.
    float KeyWidth(int32 Column, const FFXTextStyle& Style) const;
    int32 ColumnUnder(const FGeometry& Geometry, const FPointerEvent& MouseEvent) const;

    UPROPERTY()
    TObjectPtr<const UFFXMenuArt> Art;

    UPROPERTY()
    TObjectPtr<UCanvasPanel> Canvas;

    UPROPERTY()
    TArray<TObjectPtr<UFFXPlainButton>> Arrows;

    // Bot: Null but for a number.
    UPROPERTY()
    TObjectPtr<UFFXSettingSlider> Slider;

    // Bot: Parallel to Values, or empty for a value that isn't a key.
    UPROPERTY()
    TArray<TObjectPtr<UFFXKeyGlyph>> KeyGlyphs;

    FString Name;
    TArray<FString> Values;
    FString Units;
    int32 SelectedColumn = 0;
    int32 AwaitingColumn = INDEX_NONE;
    bool bPlacingSlider = false;
    bool bFocused = false;
    bool bCursorShown = true;
    bool bAvailable = true;
};
