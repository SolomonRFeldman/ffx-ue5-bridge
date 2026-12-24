#include "Menu/FFXSettingRow.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Menu/FFXKeyGlyph.h"
#include "Styling/CoreStyle.h"

namespace
{
    const FLinearColor FocusedColor(0.1f, 0.3f, 0.8f, 0.6f);
    const FLinearColor UnfocusedColor(0.0f, 0.0f, 0.0f, 0.0f);
    const FLinearColor SelectedCellColor(0.2f, 0.5f, 1.0f, 0.8f);
    constexpr float ValueWidth = 260.0f;
    constexpr float NumberWidth = 90.0f;
}

void UFFXSettingRow::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    NameText = WidgetTree->ConstructWidget<UTextBlock>();
    NameText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 18));
    NameText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
    NameText->SetClipping(EWidgetClipping::ClipToBounds);

    UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
    UHorizontalBoxSlot* NameSlot = Line->AddChildToHorizontalBox(NameText);
    NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    NameSlot->SetVerticalAlignment(VAlign_Center);
    NameSlot->SetPadding(FMargin(0.0f, 0.0f, 16.0f, 0.0f));
    Line->AddChildToHorizontalBox(Arrow(FText::FromString(TEXT("<")), false))->SetVerticalAlignment(VAlign_Center);
    Line->AddChildToHorizontalBox(ValueCell())->SetVerticalAlignment(VAlign_Center);
    Line->AddChildToHorizontalBox(SliderBox())->SetVerticalAlignment(VAlign_Center);
    Line->AddChildToHorizontalBox(Arrow(FText::FromString(TEXT(">")), true))->SetVerticalAlignment(VAlign_Center);
    Line->AddChildToHorizontalBox(ValueCell())->SetVerticalAlignment(VAlign_Center);
    Line->AddChildToHorizontalBox(NumberCell())->SetVerticalAlignment(VAlign_Center);

    Highlight = WidgetTree->ConstructWidget<UBorder>();
    Highlight->SetBrushColor(UnfocusedColor);
    Highlight->SetPadding(FMargin(12.0f, 4.0f));
    Highlight->SetContent(Line);
    WidgetTree->RootWidget = Highlight;

    SetIsFocusable(true);
    SetColumnCount(1);
}

UWidget* UFFXSettingRow::Arrow(const FText& Glyph, bool bForward)
{
    UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
    Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 18));
    Label->SetText(Glyph);

    UFFXSettingArrow* Button = WidgetTree->ConstructWidget<UFFXSettingArrow>();
    Button->SetContent(Label);
    if (bForward) Button->OnClicked.AddDynamic(this, &UFFXSettingRow::StepForward);
    else Button->OnClicked.AddDynamic(this, &UFFXSettingRow::StepBack);
    Arrows.Add(Button);
    return Button;
}

UWidget* UFFXSettingRow::ValueCell()
{
    UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
    Text->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 18));
    Text->SetJustification(ETextJustify::Center);

    UFFXKeyGlyph* Glyph = CreateWidget<UFFXKeyGlyph>(this, UFFXKeyGlyph::StaticClass());

    UHorizontalBox* Value = WidgetTree->ConstructWidget<UHorizontalBox>();
    for (UWidget* Each : TArray<UWidget*>{Text, Glyph}) Value->AddChildToHorizontalBox(Each)->SetVerticalAlignment(VAlign_Center);

    UBorder* Cell = WidgetTree->ConstructWidget<UBorder>();
    Cell->SetBrushColor(UnfocusedColor);
    Cell->SetHorizontalAlignment(HAlign_Center);
    Cell->SetContent(Value);

    USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetMinDesiredWidth(ValueWidth);
    Box->SetContent(Cell);

    ValueTexts.Add(Text);
    ValueGlyphs.Add(Glyph);
    ValueCells.Add(Cell);
    return Box;
}

UWidget* UFFXSettingRow::SliderBox()
{
    Slider = WidgetTree->ConstructWidget<UFFXSettingSlider>();
    Slider->OnValueChanged.AddDynamic(this, &UFFXSettingRow::Slide);

    USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetWidthOverride(ValueWidth);
    // Bot: Keeps the handle off the arrows at either end.
    Cast<USizeBoxSlot>(Box->SetContent(Slider))->SetPadding(FMargin(8.0f, 0.0f));
    return Box;
}

UWidget* UFFXSettingRow::NumberCell()
{
    NumberText = WidgetTree->ConstructWidget<UTextBlock>();
    NumberText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 18));
    NumberText->SetJustification(ETextJustify::Right);

    USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetMinDesiredWidth(NumberWidth);
    Box->SetContent(NumberText);
    return Box;
}

void UFFXSettingRow::SetName(const FText& Name)
{
    NameText->SetText(Name);
}

void UFFXSettingRow::SetSteppable(bool bInSteppable)
{
    bSteppable = bInSteppable;
    SetColumnCount(ColumnCount);
}

void UFFXSettingRow::SetSlider(double Min, double Max, double Step)
{
    bSlider = true;
    const TGuardValue<bool> Placing(bPlacingSlider, true);
    Slider->SetMinValue(Min);
    Slider->SetMaxValue(Max);
    Slider->SetStepSize(Step);
    SetColumnCount(1);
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

void UFFXSettingRow::SetColumnCount(int32 Count)
{
    ColumnCount = FMath::Clamp(Count, 1, ValueCells.Num());
    SelectedColumn = FMath::Min(SelectedColumn, ColumnCount - 1);
    const ESlateVisibility ArrowVisibility = bSteppable && ColumnCount == 1 ? ESlateVisibility::Visible : ESlateVisibility::Hidden;
    Arrows[0]->SetVisibility(ArrowVisibility);
    // Bot: The forward arrow sits between the two cells, so with two columns it collapses rather than leaving a gap.
    Arrows[1]->SetVisibility(ColumnCount > 1 ? ESlateVisibility::Collapsed : ArrowVisibility);
    for (int32 Column = 0; Column < ValueCells.Num(); ++Column)
    {
        ValueCells[Column]->GetParent()->SetVisibility(Column < ColumnCount && !bSlider ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
    Slider->GetParent()->SetVisibility(bSlider ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    // Bot: Keeps its room beside a single value, so every row's arrows line up.
    NumberText->GetParent()->SetVisibility(bSlider ? ESlateVisibility::Visible : ColumnCount > 1 ? ESlateVisibility::Collapsed : ESlateVisibility::Hidden);
    ShowSelection();
}

void UFFXSettingRow::Refresh(TConstArrayView<FFXSettingRowValue> Values, bool bAvailable)
{
    for (int32 Column = 0; Column < ColumnCount && Column < Values.Num(); ++Column)
    {
        const FFXSettingRowValue& Value = Values[Column];
        (bSlider ? NumberText : ValueTexts[Column])->SetText(Value.Key.IsValid() ? FText::GetEmpty() : Value.Text);
        ValueGlyphs[Column]->SetKey(Value.Key);
    }
    SetIsEnabled(bAvailable);
    SetIsFocusable(bAvailable);
}

void UFFXSettingRow::SelectColumn(int32 Column)
{
    SelectedColumn = FMath::Clamp(Column, 0, ColumnCount - 1);
    ShowSelection();
}

void UFFXSettingRow::ShowSelection()
{
    for (int32 Column = 0; Column < ValueCells.Num(); ++Column)
    {
        const bool bSelected = bFocused && ColumnCount > 1 && Column == SelectedColumn;
        ValueCells[Column]->SetBrushColor(bSelected ? SelectedCellColor : UnfocusedColor);
    }
}

FNavigationReply UFFXSettingRow::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
    const EUINavigation Direction = InNavigationEvent.GetNavigationType();
    if (Direction != EUINavigation::Left && Direction != EUINavigation::Right)
    {
        return Super::NativeOnNavigation(MyGeometry, InNavigationEvent, InDefaultReply);
    }

    const int32 Step = Direction == EUINavigation::Right ? 1 : -1;
    if (ColumnCount > 1) SelectColumn(SelectedColumn + Step);
    else OnStep.ExecuteIfBound(Step);
    return FNavigationReply::Stop();
}

FReply UFFXSettingRow::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    for (int32 Column = 0; Column < ColumnCount; ++Column)
    {
        if (!ValueCells[Column]->GetCachedGeometry().IsUnderLocation(InMouseEvent.GetScreenSpacePosition())) continue;
        SelectColumn(Column);
        SetFocus();
        OnActivate.ExecuteIfBound(Column);
        return FReply::Handled();
    }
    return Super::NativeOnMouseButtonDoubleClick(InGeometry, InMouseEvent);
}

void UFFXSettingRow::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
    Super::NativeOnAddedToFocusPath(InFocusEvent);
    bFocused = true;
    Highlight->SetBrushColor(FocusedColor);
    ShowSelection();
    OnFocused.ExecuteIfBound();
}

void UFFXSettingRow::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
    Super::NativeOnRemovedFromFocusPath(InFocusEvent);
    bFocused = false;
    Highlight->SetBrushColor(UnfocusedColor);
    ShowSelection();
}

void UFFXSettingRow::StepBack()
{
    OnStep.ExecuteIfBound(-1);
}

void UFFXSettingRow::StepForward()
{
    OnStep.ExecuteIfBound(1);
}
