#include "Menu/FFXPauseMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Menu/FFXConfirmMenu.h"
#include "Menu/FFXPromptBar.h"
#include "Menu/FFXSettingsMenu.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

#define LOCTEXT_NAMESPACE "FFXPauseMenu"

namespace
{
    void Fill(UOverlaySlot* Slot)
    {
        Slot->SetHorizontalAlignment(HAlign_Fill);
        Slot->SetVerticalAlignment(VAlign_Fill);
    }
}

void UFFXPauseMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    AddOption(LOCTEXT("Resume", "Resume"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::Resume));
    AddOption(LOCTEXT("Settings", "Settings"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::OpenSettings));
    AddOption(LOCTEXT("Quit", "Quit"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::AskToQuit));

    Screens = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>();
    Screens->SetTransitionDuration(0.0f);
    Screens->OnDisplayedWidgetChanged().AddUObject(this, &UFFXPauseMenu::HandleScreenChanged);

    Prompts = CreateWidget<UFFXPromptBar>(this, UFFXPromptBar::StaticClass());
    Prompts->AddBackPrompt(FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::Resume));

    UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
    Fill(Root->AddChildToOverlay(OptionsScreen));
    Prompts->PlaceIn(*Root);
    Fill(Root->AddChildToOverlay(Screens));
    WidgetTree->RootWidget = Root;
}

void UFFXPauseMenu::OpenSettings()
{
    Screens->AddWidget(UFFXSettingsMenu::StaticClass());
}

void UFFXPauseMenu::AskToQuit()
{
    Screens->AddWidget<UFFXConfirmMenu>(UFFXConfirmMenu::StaticClass(), [this](UFFXConfirmMenu& Menu)
    {
        Menu.Ask({
            .Question = LOCTEXT("QuitQuestion", "Return to desktop?"),
            .Yes = LOCTEXT("Confirm", "Confirm"),
            .No = LOCTEXT("Cancel", "Cancel"),
            .OnYes = [this] { Quit(); }});
    });
}

void UFFXPauseMenu::Quit()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UFFXPauseMenu::HandleScreenChanged(UCommonActivatableWidget* Screen)
{
    OptionsScreen->SetVisibility(Screen && !Screen->IsA<UFFXConfirmMenu>() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    Prompts->SetShown(!Screen);
    if (!Screen && IsActivated()) NativeGetDesiredFocusTarget()->SetFocus();
}

#undef LOCTEXT_NAMESPACE
