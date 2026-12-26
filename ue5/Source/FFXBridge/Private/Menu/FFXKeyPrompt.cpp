#include "Menu/FFXKeyPrompt.h"

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "InputAction.h"
#include "Menu/FFXKeyGlyph.h"
#include "Menu/FFXMenuKeys.h"
#include "Menu/FFXPlainButton.h"
#include "Menu/FFXText.h"

void UFFXKeyPrompt::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    Glyph = CreateWidget<UFFXKeyGlyph>(this, UFFXKeyGlyph::StaticClass());
    UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
    Line->AddChildToHorizontalBox(Glyph)->SetVerticalAlignment(VAlign_Center);

    LabelText = UFFXText::Make(*this);
    LabelText->SetVisibility(ESlateVisibility::Collapsed);
    UHorizontalBoxSlot* LabelSlot = Line->AddChildToHorizontalBox(LabelText);
    LabelSlot->SetVerticalAlignment(VAlign_Center);
    LabelSlot->SetPadding(FMargin(10.0f, 0.0f, 0.0f, 0.0f));

    UFFXPlainButton* Button = WidgetTree->ConstructWidget<UFFXPlainButton>();
    Button->SetContent(Line);
    Button->OnClicked.AddDynamic(this, &UFFXKeyPrompt::Choose);
    WidgetTree->RootWidget = Button;
    Keys = &UFFXMenuKeys::Of(*this);
    Keys->OnChanged.AddUObject(this, &UFFXKeyPrompt::ShowKey);
}

void UFFXKeyPrompt::SetActions(const FFXPromptActions& InActions)
{
    KeyboardAction = InActions.Keyboard;
    GamepadAction = InActions.Gamepad;
    ShowKey();
}

void UFFXKeyPrompt::SetLabel(const FText& Label)
{
    LabelText->SetText(Label);
    LabelText->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UFFXKeyPrompt::SetTextStyle(const FFXTextStyle& Style)
{
    LabelText->SetStyle(Style);
}

void UFFXKeyPrompt::ShowKey()
{
    const bool bGamepad = Keys->IsGamepadInUse();
    Glyph->SetKey(Keys->KeyOf(bGamepad ? GamepadAction : KeyboardAction, bGamepad));
}
