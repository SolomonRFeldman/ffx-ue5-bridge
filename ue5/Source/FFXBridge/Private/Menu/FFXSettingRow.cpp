#include "Menu/FFXSettingRow.h"

#include "Art/FFXMenuArt.h"
#include "Art/FFXMenuFont.h"
#include "Art/FFXMenuPainter.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateNoResource.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Menu/FFXDrawing.h"
#include "Menu/FFXKeyGlyph.h"
#include "Menu/FFXMenuMotion.h"
#include "Menu/FFXMenuPage.h"
#include "Menu/FFXMenuSounds.h"

namespace
{
    constexpr float RowWidth = 1680.0f;
    const FFXFade RowFade{215.0f, 200.0f};
    // Bot: The middle of the row's capitals, and of what stands beside them.
    constexpr float TextY = 37.0f;
    constexpr float MiddleY = 40.0f;

    constexpr float NameLeft = 350.0f;
    constexpr float NameWidth = 520.0f;
    constexpr float NameToKeyGap = 27.0f;
    // Bot: Of its full width; any narrower is hard to read.
    constexpr float NameSqueeze = 0.8f;
    constexpr float CursorTip = 328.0f;
    const FVector2f CursorSize(93.0f, 64.0f);

    constexpr float ValueMiddle = 1180.0f;
    constexpr float ValueWidth = 440.0f;
    constexpr float LeftArrowMiddle = 924.0f;
    constexpr float RightArrowMiddle = 1436.0f;
    const FVector2f ArrowSize(54.0f, 36.0f);
    const FVector2D ArrowReach(90.0, 80.0);

    constexpr float SliderLeft = 924.0f;
    constexpr float SliderLength = 374.0f;
    constexpr float NumberWidth = 66.0f;
    constexpr float UnitsLeft = 1488.0f;
    constexpr float UnitsWidth = 130.0f;

    constexpr float KeyHeight = 56.0f;
    constexpr float KeyColumnWidth = 290.0f;
    constexpr float KeyColumnGap = 300.0f;
    const FVector2f SelectedKeySize(106.0f, 70.0f);
    // Bot: What it leaves around a key shown as text, both sides together.
    constexpr float SelectedKeyRoom = 46.0f;

    const FColor UnavailableTint(153, 153, 153);

    void PaintPlate(FFXMenuPainter& Painter)
    {
        Painter.Fill(FFXMenuPainter::Box(0.0f, 0.0f, RowWidth, 80.0f), FColor(57, 66, 122, 127), RowFade);
        Painter.Fill(FFXMenuPainter::Box(0.0f, 1.0f, RowWidth, 3.0f), FColor(235, 235, 235, 204), RowFade);
        Painter.Fill(FFXMenuPainter::Box(0.0f, 76.0f, RowWidth, 4.0f), FColor::Black, RowFade);
        Painter.Fill(FFXMenuPainter::Box(0.0f, 80.0f, RowWidth, 8.0f), FColor(0, 0, 0, 74), RowFade);
    }
}

UFFXSettingSlider::UFFXSettingSlider()
{
    IsFocusable = false;
    MouseUsesStep = true;
    const FSlateNoResource Nothing;
    SetWidgetStyle(FSliderStyle().SetNormalBarImage(Nothing).SetHoveredBarImage(Nothing).SetDisabledBarImage(Nothing)
        .SetNormalThumbImage(Nothing).SetHoveredThumbImage(Nothing).SetDisabledThumbImage(Nothing));
}

void UFFXSettingRow::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    Art = &UFFXMenuArt::Of(*this);
    Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
    UFFXDrawing* Drawing = UFFXDrawing::Make(*this, UFFXDrawing::FDraw::CreateUObject(this, &UFFXSettingRow::Draw));
    FFXMenuPage::Place(*Canvas, *Drawing, FVector2D::ZeroVector, FVector2D(RowWidth, Pitch));
    AddArrow(LeftArrowMiddle)->OnClicked.AddDynamic(this, &UFFXSettingRow::StepBack);
    AddArrow(RightArrowMiddle)->OnClicked.AddDynamic(this, &UFFXSettingRow::StepForward);

    USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetWidthOverride(RowWidth);
    Box->SetHeightOverride(Pitch);
    Box->SetContent(Canvas);
    WidgetTree->RootWidget = Box;

    Values.SetNum(1);
    SetVisibility(ESlateVisibility::Visible);
    SetIsFocusable(true);
}

UFFXPlainButton* UFFXSettingRow::AddArrow(float Middle)
{
    UFFXPlainButton* Button = WidgetTree->ConstructWidget<UFFXPlainButton>();
    FFXMenuPage::Place(*Canvas, *Button, FVector2D(Middle, MiddleY), ArrowReach, FVector2D(0.5, 0.5));
    Arrows.Add(Button);
    return Button;
}

float UFFXSettingRow::KeyColumnX(int32 Column, int32 Count)
{
    return Count == 1 ? ValueMiddle : ValueMiddle - 120.0f + KeyColumnGap * Column;
}

void UFFXSettingRow::SetName(const FText& InName)
{
    Name = InName.ToString();
}

void UFFXSettingRow::ShowKeys(int32 Count)
{
    KeyCount = Count;
    Values.SetNum(Count);
    for (UWidget* Each : Arrows) Each->SetVisibility(ESlateVisibility::Collapsed);
    for (int32 Column = 0; Column < Count; ++Column)
    {
        UFFXKeyGlyph* Glyph = CreateWidget<UFFXKeyGlyph>(this, UFFXKeyGlyph::StaticClass());
        Glyph->SetHeight(KeyHeight);
        FFXMenuPage::Place(*Canvas, *Glyph, FVector2D(KeyColumnX(Column, Count), MiddleY), FVector2D::ZeroVector, FVector2D(0.5, 0.5));
        KeyGlyphs.Add(Glyph);
    }
}

void UFFXSettingRow::SetSlider(double Min, double Max, double Step, const FText& InUnits)
{
    Units = InUnits.ToString();
    for (UWidget* Each : Arrows) Each->SetVisibility(ESlateVisibility::Collapsed);

    Slider = WidgetTree->ConstructWidget<UFFXSettingSlider>();
    Slider->SetMinValue(Min);
    Slider->SetMaxValue(Max);
    Slider->SetStepSize(Step);
    Slider->OnValueChanged.AddDynamic(this, &UFFXSettingRow::Slide);
    FFXMenuPage::Place(*Canvas, *Slider, FVector2D(SliderLeft, 0.0), FVector2D(SliderLength, 80.0));
}

void UFFXSettingRow::SetNumber(double Number)
{
    const TGuardValue<bool> Placing(bPlacingSlider, true);
    Slider->SetValue(Number);
}

void UFFXSettingRow::Slide(float Number)
{
    if (bPlacingSlider) return;
    SetFocus();
    OnSlide.ExecuteIfBound(Number);
}

void UFFXSettingRow::Refresh(TConstArrayView<FFXSettingRowValue> InValues, bool bNowAvailable)
{
    AwaitingColumn = INDEX_NONE;
    for (int32 Column = 0; Column < Values.Num() && Column < InValues.Num(); ++Column)
    {
        const FFXSettingRowValue& Value = InValues[Column];
        if (Value.bAwaitsKey) AwaitingColumn = Column;
        Values[Column] = Value.Key.IsValid() ? FString() : Value.Text.ToString();
        if (KeyCount > 0) KeyGlyphs[Column]->SetKey(Value.Key);
    }
    bAvailable = bNowAvailable;
    for (UWidget* Each : Arrows) Each->SetIsEnabled(bAvailable);
    for (UWidget* Each : KeyGlyphs) Each->SetIsEnabled(bAvailable);
    if (Slider) Slider->SetIsEnabled(bAvailable);
}

void UFFXSettingRow::Draw(FFXMenuPainter& Painter) const
{
    const FFXTextStyle Style = bAvailable ? FFXTextStyle::List() : FFXTextStyle::List().Unavailable();

    PaintPlate(Painter);
    const float WidthForName = KeyCount > 0 ? KeyColumnX(0, KeyCount) - KeyWidth(0, Style) / 2.0f - NameToKeyGap - NameLeft : NameWidth;
    Painter.Text(FFXMenuFont(*Art).Shortened(Name, Style, WidthForName / NameSqueeze), FVector2f(NameLeft, TextY), Style, HAlign_Left, WidthForName);
    // Bot: FFX's cursor too waits until its list has unfolded.
    if (bFocused && GetRenderOpacity() >= 1.0f)
    {
        Painter.Picture(Art->Cursor, FFXMenuPainter::Box(CursorTip - CursorSize.X + FFXMenuMotion::CursorSway(), MiddleY - CursorSize.Y / 2.0f, CursorSize.X, CursorSize.Y));
    }

    if (KeyCount > 0) PaintKeys(Painter, Style);
    else if (Slider) PaintSlider(Painter);
    else
    {
        const FColor Tint = bAvailable ? FColor::White : UnavailableTint;
        Painter.Picture(Art->LeftArrow, FFXMenuPainter::Centered(LeftArrowMiddle, MiddleY - 1.0f, ArrowSize.X, ArrowSize.Y), Tint);
        Painter.Picture(Art->RightArrow, FFXMenuPainter::Centered(RightArrowMiddle, MiddleY - 1.0f, ArrowSize.X, ArrowSize.Y), Tint);
        Painter.Text(Values[0], FVector2f(ValueMiddle, TextY), Style, HAlign_Center, ValueWidth);
    }
}

void UFFXSettingRow::PaintSlider(FFXMenuPainter& Painter) const
{
    const FColor Tint = bAvailable ? FColor::White : UnavailableTint;
    const float Filled = SliderLength * Slider->GetNormalizedValue();
    Painter.Stretched(Art->SliderTrack, FFXMenuPainter::Box(SliderLeft - 8.0f, 30.0f, SliderLength + 16.0f, 18.0f), 16.0f, 21.0f, Tint);
    // Bot: Any shorter, its round ends would overlap; the knob covers it anyway.
    if (Filled > 24.0f) Painter.Stretched(Art->SliderFill, FFXMenuPainter::Box(SliderLeft, 31.0f, Filled, 16.0f), 12.0f, 12.0f, Tint);
    Painter.Stretched(Art->SliderFrame, FFXMenuPainter::Box(SliderLeft - 10.0f, 28.0f, SliderLength + 20.0f, 22.0f), 20.0f, 27.0f, Tint);
    Painter.Picture(Art->NumberDisc, FFXMenuPainter::Centered(SliderLeft + Filled, 38.5f, 46.0f, 45.0f), Tint);

    const FFXTextStyle Style = bAvailable ? FFXTextStyle::List() : FFXTextStyle::List().Unavailable();
    Painter.Picture(Art->NumberDisc, FFXMenuPainter::Centered(RightArrowMiddle, 39.5f, 88.0f, 87.0f));
    Painter.Text(Values[0], FVector2f(RightArrowMiddle, MiddleY), Style, HAlign_Center, NumberWidth);
    Painter.Text(Units, FVector2f(UnitsLeft, TextY), Style, HAlign_Left, UnitsWidth);
}

void UFFXSettingRow::PaintKeys(FFXMenuPainter& Painter, const FFXTextStyle& Style) const
{
    for (int32 Column = 0; Column < KeyCount; ++Column)
    {
        const float Middle = KeyColumnX(Column, KeyCount);
        // Bot: A column waiting for its key holds a sentence, too long for the square.
        if (bFocused && Column == SelectedColumn && Column != AwaitingColumn)
        {
            Painter.Stretched(Art->SelectedKey, FFXMenuPainter::Centered(Middle, MiddleY - 1.0f, KeyWidth(Column, Style), SelectedKeySize.Y), 12.0f, 20.0f);
        }
        Painter.Text(Values[Column], FVector2f(Middle, TextY), Style, HAlign_Center, KeyColumnWidth);
    }
}

float UFFXSettingRow::KeyWidth(int32 Column, const FFXTextStyle& Style) const
{
    const float Shown = Values[Column].IsEmpty() ? KeyGlyphs[Column]->GetDesiredSize().X : FFXMenuFont(*Art).WidthOf(Values[Column], Style);
    return FMath::Max(SelectedKeySize.X, Shown + SelectedKeyRoom);
}

void UFFXSettingRow::SelectColumn(int32 Column)
{
    const int32 Selected = FMath::Clamp(Column, 0, KeyCount - 1);
    if (Selected == SelectedColumn) return;
    SelectedColumn = Selected;
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Move);
}

int32 UFFXSettingRow::ColumnUnder(const FGeometry& Geometry, const FPointerEvent& MouseEvent) const
{
    const float X = Geometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()).X;
    for (int32 Column = 0; Column < KeyCount; ++Column)
    {
        if (FMath::Abs(X - KeyColumnX(Column, KeyCount)) <= KeyColumnWidth / 2.0f) return Column;
    }
    return INDEX_NONE;
}

FNavigationReply UFFXSettingRow::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
    const EUINavigation Direction = InNavigationEvent.GetNavigationType();
    if (Direction != EUINavigation::Left && Direction != EUINavigation::Right)
    {
        return Super::NativeOnNavigation(MyGeometry, InNavigationEvent, InDefaultReply);
    }

    const int32 Step = Direction == EUINavigation::Right ? 1 : -1;
    if (KeyCount > 0) SelectColumn(SelectedColumn + Step);
    else OnStep.ExecuteIfBound(Step);
    return FNavigationReply::Stop();
}

FReply UFFXSettingRow::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    const int32 Column = ColumnUnder(InGeometry, InMouseEvent);
    if (Column == INDEX_NONE) return Super::NativeOnMouseButtonDoubleClick(InGeometry, InMouseEvent);
    SelectColumn(Column);
    SetFocus();
    OnActivate.ExecuteIfBound(Column);
    return FReply::Handled();
}

void UFFXSettingRow::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
    Super::NativeOnAddedToFocusPath(InFocusEvent);
    bFocused = true;
    if (InFocusEvent.GetCause() == EFocusCause::Navigation) UFFXMenuSounds::Play(*this, EFFXMenuSound::Move);
    OnFocused.ExecuteIfBound();
}

void UFFXSettingRow::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
    Super::NativeOnRemovedFromFocusPath(InFocusEvent);
    bFocused = false;
}

void UFFXSettingRow::StepBack()
{
    OnStep.ExecuteIfBound(-1);
}

void UFFXSettingRow::StepForward()
{
    OnStep.ExecuteIfBound(1);
}
