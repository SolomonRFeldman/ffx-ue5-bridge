#include "Menu/FFXPromptBar.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputSettings.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "ICommonInputModule.h"
#include "Menu/FFXKeyPrompt.h"
#include "Menu/FFXMenuInputSettings.h"

#define LOCTEXT_NAMESPACE "FFXPromptBar"

void UFFXPromptBar::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    Line = WidgetTree->ConstructWidget<UHorizontalBox>();
    WidgetTree->RootWidget = Line;
    SetShown(true);
}

void UFFXPromptBar::PlaceIn(UOverlay& Screen)
{
    UOverlaySlot* Corner = Screen.AddChildToOverlay(this);
    Corner->SetHorizontalAlignment(HAlign_Right);
    Corner->SetVerticalAlignment(VAlign_Bottom);
    Corner->SetPadding(FMargin(0.0f, 0.0f, 48.0f, 24.0f));
}

UFFXKeyPrompt* UFFXPromptBar::AddPrompt(const FText& Label, const FFXPromptActions& Actions, FSimpleDelegate OnChosen)
{
    UFFXKeyPrompt* Prompt = CreateWidget<UFFXKeyPrompt>(this, UFFXKeyPrompt::StaticClass());
    Prompt->SetActions(Actions);
    Prompt->SetLabel(Label);
    Prompt->OnChosen = MoveTemp(OnChosen);
    Line->AddChildToHorizontalBox(Prompt)->SetPadding(FMargin(12.0f, 0.0f, 0.0f, 0.0f));
    return Prompt;
}

UFFXKeyPrompt* UFFXPromptBar::AddBackPrompt(FSimpleDelegate OnChosen)
{
    // Bot: Escape goes back in every menu, while Cancel's keys don't in the settings.
    return AddPrompt(LOCTEXT("Back", "Back"), {UFFXMenuInputSettings::Pause(), ICommonInputModule::GetSettings().GetEnhancedInputBackAction()}, MoveTemp(OnChosen));
}

void UFFXPromptBar::SetShown(bool bShown)
{
    SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

#undef LOCTEXT_NAMESPACE
