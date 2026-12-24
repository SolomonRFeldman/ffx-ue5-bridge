#include "Menu/FFXConfirmMenu.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputSettings.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "ICommonInputModule.h"
#include "Menu/FFXMenuKeys.h"
#include "Menu/FFXMenuOption.h"
#include "Styling/CoreStyle.h"

namespace
{
    const FLinearColor ConfirmPanelColor(0.13f, 0.16f, 0.23f, 0.88f);
}

void UFFXConfirmMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    YesOption = AddOption(FText::GetEmpty(), FSimpleDelegate::CreateUObject(this, &UFFXConfirmMenu::Answer, true));
    NoOption = AddOption(FText::GetEmpty(), FSimpleDelegate::CreateUObject(this, &UFFXConfirmMenu::Answer, false));
    Keys = &UFFXMenuKeys::Of(*this);
    Keys->OnChanged.AddUObject(this, &UFFXConfirmMenu::ShowKeys);
    ShowKeys();
}

UWidget* UFFXConfirmMenu::BuildScreen()
{
    QuestionText = WidgetTree->ConstructWidget<UTextBlock>();
    QuestionText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 28));
    DetailText = WidgetTree->ConstructWidget<UTextBlock>();
    DetailText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 18));
    OptionsRow = WidgetTree->ConstructWidget<UHorizontalBox>();

    UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>();
    Lines->AddChildToVerticalBox(QuestionText)->SetHorizontalAlignment(HAlign_Center);
    UVerticalBoxSlot* DetailSlot = Lines->AddChildToVerticalBox(DetailText);
    DetailSlot->SetHorizontalAlignment(HAlign_Center);
    DetailSlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
    UVerticalBoxSlot* OptionsSlot = Lines->AddChildToVerticalBox(OptionsRow);
    OptionsSlot->SetHorizontalAlignment(HAlign_Center);
    OptionsSlot->SetPadding(FMargin(0.0f, 28.0f, 0.0f, 0.0f));

    UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
    Panel->SetBrushColor(ConfirmPanelColor);
    Panel->SetPadding(FMargin(64.0f, 36.0f));
    Panel->SetContent(Lines);

    // Bot: Clear, as the menu behind already darkens the game, but it keeps the mouse off that menu.
    UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
    Backdrop->SetBrushColor(FLinearColor::Transparent);
    Backdrop->SetHorizontalAlignment(HAlign_Center);
    Backdrop->SetVerticalAlignment(VAlign_Center);
    Backdrop->SetContent(Panel);
    return Backdrop;
}

void UFFXConfirmMenu::PlaceOption(UFFXMenuOption& Option)
{
    Option.CenterLabel();
    OptionsRow->AddChildToHorizontalBox(&Option)->SetPadding(FMargin(16.0f, 0.0f));
}

void UFFXConfirmMenu::Ask(FFXConfirmation InConfirmation)
{
    Confirmation = MoveTemp(InConfirmation);
    QuestionText->SetText(Confirmation.Question);
    DetailText->SetText(Confirmation.Detail);
    DetailText->SetVisibility(Confirmation.Detail.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    YesOption->SetLabel(Confirmation.Yes);
    NoOption->SetLabel(Confirmation.No);
    ForgetLastChosen();
}

void UFFXConfirmMenu::Answer(bool bYes)
{
    // Bot: Taken first, since the answer can ask the next question in this same menu.
    const TFunction<void()> OnAnswer = MoveTemp(bYes ? Confirmation.OnYes : Confirmation.OnNo);
    DeactivateWidget();
    if (OnAnswer) OnAnswer();
}

void UFFXConfirmMenu::ShowKeys()
{
    const UCommonInputSettings& Actions = ICommonInputModule::GetSettings();
    const bool bGamepad = Keys->IsGamepadInUse();
    YesOption->SetKey(bGamepad ? Keys->KeyOf(Actions.GetEnhancedInputClickAction(), true) : FKey());
    NoOption->SetKey(bGamepad ? Keys->KeyOf(Actions.GetEnhancedInputBackAction(), true) : FKey());
    for (UFFXMenuOption* Option : {YesOption.Get(), NoOption.Get()}) Option->SetHighlightShown(!bGamepad);
}

void UFFXConfirmMenu::HandleSelectAction()
{
    if (Keys->IsGamepadInUse()) Answer(true);
    else Super::HandleSelectAction();
}

bool UFFXConfirmMenu::NativeOnHandleBackAction()
{
    if (Keys->IsGamepadInUse()) Answer(false);
    else DeactivateWidget();
    return true;
}

FNavigationReply UFFXConfirmMenu::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
    if (Keys->IsGamepadInUse()) return FNavigationReply::Explicit(nullptr);

    // Bot: Never by position, which would reach the menu behind.
    switch (InNavigationEvent.GetNavigationType())
    {
    case EUINavigation::Left: return FNavigationReply::Explicit(YesOption->TakeWidget());
    case EUINavigation::Right: return FNavigationReply::Explicit(NoOption->TakeWidget());
    default: return FNavigationReply::Explicit(nullptr);
    }
}
