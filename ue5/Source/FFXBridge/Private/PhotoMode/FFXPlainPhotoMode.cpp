#include "PhotoMode/FFXPlainPhotoMode.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "InputAction.h"
#include "Menu/FFXKeyPrompt.h"
#include "Menu/FFXMenuPage.h"
#include "Menu/FFXMessageWindow.h"
#include "Menu/FFXPromptBar.h"
#include "PhotoMode/FFXPhotoModeInputSettings.h"

#define LOCTEXT_NAMESPACE "FFXPhotoMode"

void UFFXPlainPhotoMode::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    Prompts = WidgetTree->ConstructWidget<UCanvasPanel>();
    const UFFXPhotoModeInputSettings& Input = *GetDefault<UFFXPhotoModeInputSettings>();

    UFFXPromptBar& Flying = AddPromptBar(*Prompts, 1);
    AddPrompt(Flying, LOCTEXT("Move", "Move"), {Input.MoveAction});
    AddPrompt(Flying, LOCTEXT("Look", "Look/Rotate"), {Input.LookAction, Input.TurnAction});
    AddPrompt(Flying, LOCTEXT("Rise", "Move Up/Down"), {Input.RiseAction});
    AddPrompt(Flying, LOCTEXT("FieldOfView", "Field of View"), {Input.FieldOfViewAction});
    AddPrompt(Flying, LOCTEXT("Slow", "Slow Mode (hold)"), {Input.SlowAction});

    UFFXPromptBar& Buttons = AddPromptBar(*Prompts, 0);
    AddPrompt(Buttons, LOCTEXT("Reset", "Reset Position"), {Input.ResetAction});
    AddPrompt(Buttons, LOCTEXT("Screenshot", "Take Screenshot"), {Input.ScreenshotAction});
    AddPrompt(Buttons, LOCTEXT("Hide", "Hide User Interface"), {Input.HidePromptsAction});
    AddPrompt(Buttons, LOCTEXT("Leave", "Exit Photo Mode"), {Input.LeaveAction});

    UCanvasPanel* Page = WidgetTree->ConstructWidget<UCanvasPanel>();
    FFXMenuPage::Place(*Page, *Prompts, FVector2D::ZeroVector, FFXMenuPage::Size);
    SavedMessage = CreateWidget<UFFXMessageWindow>(this, UFFXMessageWindow::StaticClass());
    SavedMessage->PlaceIn(*Page);
    WidgetTree->RootWidget = FFXMenuPage::FitToScreen(*WidgetTree, *Page);
}

void UFFXPlainPhotoMode::OnScreenshotSaved_Implementation(const FString& Folder)
{
    SavedMessage->Show(FText::Format(LOCTEXT("Saved", "Screenshot saved to: {0}"), FText::FromString(Folder)));
}

void UFFXPlainPhotoMode::ShowOverlay(bool bShown)
{
    Prompts->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

UFFXPromptBar& UFFXPlainPhotoMode::AddPromptBar(UCanvasPanel& Page, int32 BarsBelow)
{
    UFFXPromptBar* Bar = CreateWidget<UFFXPromptBar>(this, UFFXPromptBar::StaticClass());
    Bar->SetTextStyle(FFXTextStyle::Help());
    Bar->PlaceIn(Page, BarsBelow);
    return *Bar;
}

void UFFXPlainPhotoMode::AddPrompt(UFFXPromptBar& Bar, const FText& Label, const TArray<TSoftObjectPtr<UInputAction>>& Actions)
{
    FFXPromptKeys Prompted;
    for (const TSoftObjectPtr<UInputAction>& Action : Actions)
    {
        Prompted.Keyboard.Append(KeysOf(Action, false));
        Prompted.Gamepad.Append(KeysOf(Action, true));
    }
    Bar.AddPrompt(Label, Prompted);
}

#undef LOCTEXT_NAMESPACE
