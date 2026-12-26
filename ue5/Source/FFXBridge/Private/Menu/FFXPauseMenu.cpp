#include "Menu/FFXPauseMenu.h"

#include "Art/FFXMenuMotion.h"
#include "Art/FFXMenuPainter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Menu/FFXConfirmMenu.h"
#include "Menu/FFXDrawing.h"
#include "Menu/FFXMenuPage.h"
#include "Menu/FFXMenuSounds.h"
#include "Menu/FFXPromptBar.h"
#include "Menu/FFXSettingsMenu.h"
#include "PhotoMode/FFXPlainPhotoMode.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

#define LOCTEXT_NAMESPACE "FFXPauseMenu"

namespace
{
    // Bot: Over the game: a blur, an even shade, then a dark blue one fading out from the left behind the options.
    constexpr float BlurShareOfHeight = 4.0f / 1440.0f;
    const FColor GameShade(0, 0, 0, 51);
    const FColor LeftShade(6, 10, 30, 153);
    constexpr float LeftShadeShareOfWidth = 0.6f;
}

void UFFXPauseMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    AddOption(LOCTEXT("Resume", "Resume"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::Resume));
    AddOption(LOCTEXT("PhotoMode", "Photo Mode"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::OpenPhotoMode));
    AddOption(LOCTEXT("Settings", "Settings"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::OpenSettings));
    AddOption(LOCTEXT("Quit", "Quit"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::AskToQuit));

    Screens = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>();
    Screens->SetTransitionDuration(0.0f);
    Screens->OnDisplayedWidgetChanged().AddUObject(this, &UFFXPauseMenu::HandleScreenChanged);

    Prompts = CreateWidget<UFFXPromptBar>(this, UFFXPromptBar::StaticClass());
    Prompts->SetTextStyle(FFXTextStyle::Help());
    Prompts->AddBackPrompt(FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::HandlePauseAction));
    Prompts->PlaceIn(*Page);

    UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
    FFXMenuPage::Fill(*Root, *OptionsScreen);
    FFXMenuPage::Fill(*Root, *Screens);
    WidgetTree->RootWidget = Root;
}

UWidget* UFFXPauseMenu::BuildScreen()
{
    UOverlay* OverGame = WidgetTree->ConstructWidget<UOverlay>();
    FFXMenuPage::Fill(*OverGame, *UFFXDrawing::Make(*this, UFFXDrawing::FDraw::CreateUObject(this, &UFFXPauseMenu::DrawBackdrop)));
    FFXMenuPage::Fill(*OverGame, *Super::BuildScreen());
    return OverGame;
}

void UFFXPauseMenu::NativeOnActivated()
{
    Super::NativeOnActivated();
    OpenedAt = FFXMenuMotion::Now();
    SlideOptionsIn();
}

void UFFXPauseMenu::HandlePauseAction()
{
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Cancel);
    Super::HandlePauseAction();
}

bool UFFXPauseMenu::NativeOnHandleBackAction()
{
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Cancel);
    return Super::NativeOnHandleBackAction();
}

void UFFXPauseMenu::DrawBackdrop(FFXMenuPainter& Painter) const
{
    const FVector2f Size = Painter.Size();
    const float Shown = FFXMenuMotion::Unfolded(FFXMenuMotion::Now() - OpenedAt);
    Painter.Blur(Size.Y * BlurShareOfHeight * Shown);
    Painter.BlendOpacity(Shown);
    Painter.Fill(Painter.Whole(), GameShade);
    const float LeftWidth = Size.X * LeftShadeShareOfWidth;
    Painter.Fill(FFXMenuPainter::Box(0.0f, 0.0f, LeftWidth, Size.Y), LeftShade, {0.0f, LeftWidth, true});
}

void UFFXPauseMenu::OpenPhotoMode()
{
    Screens->AddWidget(UFFXPlainPhotoMode::StaticClass());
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
    const bool bWereHidden = OptionsScreen->GetVisibility() == ESlateVisibility::Collapsed;
    const bool bHidden = Screen && !Screen->IsA<UFFXConfirmMenu>();
    OptionsScreen->SetVisibility(bHidden ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (bWereHidden && !bHidden) SlideOptionsIn();
    Prompts->SetShown(!Screen);
    if (!Screen && IsActivated()) NativeGetDesiredFocusTarget()->SetFocus();
}

#undef LOCTEXT_NAMESPACE
