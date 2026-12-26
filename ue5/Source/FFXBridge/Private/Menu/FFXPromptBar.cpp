#include "Menu/FFXPromptBar.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputSettings.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "ICommonInputModule.h"
#include "Menu/FFXKeyPrompt.h"
#include "Menu/FFXMenuInputSettings.h"
#include "Menu/FFXMenuPage.h"

#define LOCTEXT_NAMESPACE "FFXPromptBar"

void UFFXPromptBar::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    Line = WidgetTree->ConstructWidget<UHorizontalBox>();
    WidgetTree->RootWidget = Line;
    SetShown(true);
}

void UFFXPromptBar::PlaceIn(UCanvasPanel& Page, int32 BarsBelow)
{
    constexpr double BarHeight = 72.0;
    // Bot: The lettering ends as far from the frame on the right as below.
    FFXMenuPage::Place(Page, *this, FVector2D(2483.0, 1348.0 - BarHeight * BarsBelow), FVector2D::ZeroVector, FVector2D(1.0, 0.5));
}

UFFXKeyPrompt* UFFXPromptBar::AddPrompt(const FText& Label, const FFXPromptActions& Actions, FSimpleDelegate OnChosen)
{
    UFFXKeyPrompt* Prompt = AddLabelled(Label);
    Prompt->SetActions(Actions);
    Prompt->OnChosen = MoveTemp(OnChosen);
    return Prompt;
}

UFFXKeyPrompt* UFFXPromptBar::AddPrompt(const FText& Label, const FFXPromptKeys& Keys)
{
    UFFXKeyPrompt* Prompt = AddLabelled(Label);
    Prompt->SetKeys(Keys);
    return Prompt;
}

UFFXKeyPrompt* UFFXPromptBar::AddLabelled(const FText& Label)
{
    UFFXKeyPrompt* Prompt = CreateWidget<UFFXKeyPrompt>(this, UFFXKeyPrompt::StaticClass());
    Prompt->SetLabel(Label);
    Prompt->SetTextStyle(Style);
    Line->AddChildToHorizontalBox(Prompt)->SetPadding(FMargin(50.0f, 0.0f, 0.0f, 0.0f));
    return Prompt;
}

UFFXKeyPrompt* UFFXPromptBar::AddBackPrompt(FSimpleDelegate OnChosen)
{
    // Bot: Escape goes back in every menu, while Cancel's keys don't in the settings.
    return AddPrompt(LOCTEXT("Back", "Back"), FFXPromptActions{UFFXMenuInputSettings::Pause(), ICommonInputModule::GetSettings().GetEnhancedInputBackAction()}, MoveTemp(OnChosen));
}

void UFFXPromptBar::SetShown(bool bShown)
{
    SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

#undef LOCTEXT_NAMESPACE
