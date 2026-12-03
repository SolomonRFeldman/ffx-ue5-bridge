#include "Menu/FFXSettingRow.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"

namespace
{
    const FLinearColor FocusedColor(0.1f, 0.3f, 0.8f, 0.6f);
    const FLinearColor UnfocusedColor(0.0f, 0.0f, 0.0f, 0.0f);
}

void UFFXSettingRow::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 18);

    NameText = WidgetTree->ConstructWidget<UTextBlock>();
    NameText->SetFont(Font);

    ValueText = WidgetTree->ConstructWidget<UTextBlock>();
    ValueText->SetFont(Font);
    ValueText->SetJustification(ETextJustify::Center);
    USizeBox* ValueBox = WidgetTree->ConstructWidget<USizeBox>();
    ValueBox->SetWidthOverride(260.0f);
    ValueBox->SetContent(ValueText);

    UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
    UHorizontalBoxSlot* NameSlot = Line->AddChildToHorizontalBox(NameText);
    NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    NameSlot->SetVerticalAlignment(VAlign_Center);
    Line->AddChildToHorizontalBox(Arrow(FText::FromString(TEXT("<")), false))->SetVerticalAlignment(VAlign_Center);
    Line->AddChildToHorizontalBox(ValueBox)->SetVerticalAlignment(VAlign_Center);
    Line->AddChildToHorizontalBox(Arrow(FText::FromString(TEXT(">")), true))->SetVerticalAlignment(VAlign_Center);

    Highlight = WidgetTree->ConstructWidget<UBorder>();
    Highlight->SetBrushColor(UnfocusedColor);
    Highlight->SetPadding(FMargin(12.0f, 4.0f));
    Highlight->SetContent(Line);
    WidgetTree->RootWidget = Highlight;

    SetIsFocusable(true);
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
    return Button;
}

void UFFXSettingRow::SetName(const FText& Name)
{
    NameText->SetText(Name);
}

void UFFXSettingRow::Refresh(const FText& Value, bool bAvailable)
{
    ValueText->SetText(Value);
    SetIsEnabled(bAvailable);
    SetIsFocusable(bAvailable);
}

FNavigationReply UFFXSettingRow::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
    const EUINavigation Direction = InNavigationEvent.GetNavigationType();
    if (Direction != EUINavigation::Left && Direction != EUINavigation::Right)
    {
        return Super::NativeOnNavigation(MyGeometry, InNavigationEvent, InDefaultReply);
    }

    OnStep.ExecuteIfBound(Direction == EUINavigation::Right ? 1 : -1);
    return FNavigationReply::Stop();
}

FReply UFFXSettingRow::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    if (bStepsOnAccept && FSlateApplication::Get().GetNavigationActionFromKey(InKeyEvent) == EUINavigationAction::Accept)
    {
        OnStep.ExecuteIfBound(1);
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UFFXSettingRow::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
    Super::NativeOnAddedToFocusPath(InFocusEvent);
    Highlight->SetBrushColor(FocusedColor);
}

void UFFXSettingRow::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
    Super::NativeOnRemovedFromFocusPath(InFocusEvent);
    Highlight->SetBrushColor(UnfocusedColor);
}

void UFFXSettingRow::StepBack()
{
    OnStep.ExecuteIfBound(-1);
}

void UFFXSettingRow::StepForward()
{
    OnStep.ExecuteIfBound(1);
}
