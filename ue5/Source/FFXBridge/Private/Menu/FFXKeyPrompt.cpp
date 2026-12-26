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

    GlyphLine = WidgetTree->ConstructWidget<UHorizontalBox>();
    UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
    Line->AddChildToHorizontalBox(GlyphLine)->SetVerticalAlignment(VAlign_Center);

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
    Keys->OnChanged.AddUObject(this, &UFFXKeyPrompt::ShowKeys);
}

void UFFXKeyPrompt::SetActions(const FFXPromptActions& InActions)
{
    KeyboardAction = InActions.Keyboard;
    GamepadAction = InActions.Gamepad;
    ShowKeys();
}

void UFFXKeyPrompt::SetKeys(const FFXPromptKeys& InKeys)
{
    FixedKeys = InKeys;
    ShowKeys();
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

TArray<FKey> UFFXKeyPrompt::KeysToShow() const
{
    const bool bGamepad = Keys->IsGamepadInUse();
    if (FixedKeys) return bGamepad ? FixedKeys->Gamepad : FixedKeys->Keyboard;
    return {Keys->KeyOf(bGamepad ? GamepadAction : KeyboardAction, bGamepad)};
}

void UFFXKeyPrompt::ShowKeys()
{
    const TArray<FKey> Shown = KeysToShow();
    while (Glyphs.Num() < Shown.Num())
    {
        UFFXKeyGlyph* Glyph = CreateWidget<UFFXKeyGlyph>(this, UFFXKeyGlyph::StaticClass());
        Glyph->SetNameGap(12.0f);
        GlyphLine->AddChildToHorizontalBox(Glyph)->SetVerticalAlignment(VAlign_Center);
        Glyphs.Add(Glyph);
    }
    for (int32 Index = 0; Index < Glyphs.Num(); ++Index) Glyphs[Index]->SetKey(Shown.IsValidIndex(Index) ? Shown[Index] : FKey());
}
