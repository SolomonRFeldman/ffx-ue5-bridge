#include "Menu/FFXOptionsMenu.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputSettings.h"
#include "Components/CanvasPanel.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "ICommonInputModule.h"
#include "Input/CommonUIInputTypes.h"
#include "Menu/FFXMenuOption.h"
#include "Menu/FFXMenuPage.h"

namespace
{
    const FVector2D OptionsPosition(112.0, 72.0);
    constexpr float GapBetweenOptions = 13.0f;
}

void UFFXOptionsMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (const UInputAction* Click = ICommonInputModule::GetSettings().GetEnhancedInputClickAction())
    {
        RegisterUIActionBinding(FBindUIActionArgs(Click, false, FSimpleDelegate::CreateUObject(this, &UFFXOptionsMenu::HandleSelectAction)));
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: CommonUI has no click action: set Enhanced Input Click Action in its input data."));
    }

    OptionsScreen = BuildScreen();
    OptionsScreen->SetVisibility(ESlateVisibility::Visible);
    WidgetTree->RootWidget = OptionsScreen;

    // Bot: A click beside the options focuses the menu, which hands focus back to an option, so the keys keep working.
    SetIsFocusable(true);
}

UWidget* UFFXOptionsMenu::BuildScreen()
{
    Column = WidgetTree->ConstructWidget<UVerticalBox>();

    Page = WidgetTree->ConstructWidget<UCanvasPanel>();
    FFXMenuPage::Place(*Page, *Column, OptionsPosition);
    return FFXMenuPage::FitToScreen(*WidgetTree, *Page);
}

void UFFXOptionsMenu::PlaceOption(UFFXMenuOption& Option)
{
    Column->AddChildToVerticalBox(&Option)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, GapBetweenOptions));
}

UFFXMenuOption* UFFXOptionsMenu::AddOption(const FText& Label, FSimpleDelegate OnChosen)
{
    UFFXMenuOption* Option = CreateWidget<UFFXMenuOption>(this, UFFXMenuOption::StaticClass());
    Option->SetLabel(Label);
    Option->OnChosen.BindWeakLambda(this, [this, Option, OnChosen = MoveTemp(OnChosen)]
    {
        LastChosen = Option;
        OnChosen.ExecuteIfBound();
    });
    PlaceOption(*Option);
    Options.Add(Option);
    return Option;
}

void UFFXOptionsMenu::StartOn(UFFXMenuOption& Option)
{
    LastChosen = &Option;
}

void UFFXOptionsMenu::SlideOptionsIn()
{
    for (int32 Index = 0; Index < Options.Num(); ++Index) Options[Index]->SlideIn(Index);
}

UWidget* UFFXOptionsMenu::NativeGetDesiredFocusTarget() const
{
    // Bot: CommonUI asks again when the player switches between keyboard and controller, which mustn't move the choice.
    if (UFFXMenuOption* Focused = FocusedOption()) return Focused;
    return LastChosen.IsValid() ? LastChosen.Get() : Options[0].Get();
}

FReply UFFXOptionsMenu::NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent)
{
    return FReply::Handled().SetUserFocus(NativeGetDesiredFocusTarget()->TakeWidget(), InFocusEvent.GetCause());
}

UFFXMenuOption* UFFXOptionsMenu::FocusedOption() const
{
    const TObjectPtr<UFFXMenuOption>* Focused = Options.FindByPredicate([](const UFFXMenuOption* Option) { return Option->HasAnyUserFocus(); });
    return Focused ? Focused->Get() : nullptr;
}

void UFFXOptionsMenu::HandleSelectAction()
{
    if (UFFXMenuOption* Focused = FocusedOption()) Focused->Choose();
}
