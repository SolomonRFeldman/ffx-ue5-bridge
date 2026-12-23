#include "Menu/FFXPauseMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Menu/FFXQuitMenu.h"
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

    using FScreenClass = TSubclassOf<UCommonActivatableWidget>;
    AddOption(LOCTEXT("Resume", "Resume"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::Resume));
    AddOption(LOCTEXT("Settings", "Settings"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::OpenScreen, FScreenClass(UFFXSettingsMenu::StaticClass())));
    AddOption(LOCTEXT("Quit", "Quit"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::OpenScreen, FScreenClass(UFFXQuitMenu::StaticClass())));

    Screens = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>();
    Screens->SetTransitionDuration(0.0f);
    Screens->OnDisplayedWidgetChanged().AddUObject(this, &UFFXPauseMenu::HandleScreenChanged);

    UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
    Fill(Root->AddChildToOverlay(OptionsScreen));
    Fill(Root->AddChildToOverlay(Screens));
    WidgetTree->RootWidget = Root;
}

void UFFXPauseMenu::OpenScreen(TSubclassOf<UCommonActivatableWidget> Screen)
{
    Screens->AddWidget(Screen);
}

void UFFXPauseMenu::HandleScreenChanged(UCommonActivatableWidget* Screen)
{
    OptionsScreen->SetVisibility(Screen ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (!Screen && IsActivated()) NativeGetDesiredFocusTarget()->SetFocus();
}

#undef LOCTEXT_NAMESPACE
