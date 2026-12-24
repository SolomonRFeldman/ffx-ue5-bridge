#include "Menu/FFXMenuOption.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Menu/FFXKeyGlyph.h"
#include "Styling/CoreStyle.h"

namespace
{
    const FLinearColor FocusedOptionColor(0.1f, 0.3f, 0.8f, 0.6f);
}

void UFFXMenuOption::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    LabelText = WidgetTree->ConstructWidget<UTextBlock>();
    LabelText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 28));

    Glyph = CreateWidget<UFFXKeyGlyph>(this, UFFXKeyGlyph::StaticClass());

    UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
    UHorizontalBoxSlot* GlyphSlot = Line->AddChildToHorizontalBox(Glyph);
    GlyphSlot->SetVerticalAlignment(VAlign_Center);
    GlyphSlot->SetPadding(FMargin(0.0f, 0.0f, 10.0f, 0.0f));
    Line->AddChildToHorizontalBox(LabelText)->SetVerticalAlignment(VAlign_Center);

    Highlight = WidgetTree->ConstructWidget<UBorder>();
    Highlight->SetBrushColor(FLinearColor::Transparent);
    Highlight->SetPadding(FMargin(16.0f, 6.0f, 48.0f, 6.0f));
    Highlight->SetContent(Line);
    WidgetTree->RootWidget = Highlight;

    // Bot: Slate's directional navigation finds only widgets that can be hit, which a user widget by default can't.
    SetVisibility(ESlateVisibility::Visible);
    SetIsFocusable(true);
}

void UFFXMenuOption::SetLabel(const FText& Label)
{
    LabelText->SetText(Label);
}

void UFFXMenuOption::CenterLabel()
{
    Highlight->SetPadding(FMargin(32.0f, 6.0f));
}

void UFFXMenuOption::SetKey(const FKey& Key)
{
    Glyph->SetKey(Key);
}

void UFFXMenuOption::SetHighlightShown(bool bShown)
{
    bHighlightShown = bShown;
    ShowHighlight();
}

void UFFXMenuOption::ShowHighlight()
{
    Highlight->SetBrushColor(bInFocusPath && bHighlightShown ? FocusedOptionColor : FLinearColor::Transparent);
}

void UFFXMenuOption::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
    Super::NativeOnAddedToFocusPath(InFocusEvent);
    bInFocusPath = true;
    ShowHighlight();
}

void UFFXMenuOption::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
    Super::NativeOnRemovedFromFocusPath(InFocusEvent);
    bInFocusPath = false;
    ShowHighlight();
}

void UFFXMenuOption::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
    SetFocus();
}

FReply UFFXMenuOption::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton) return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
    return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UFFXMenuOption::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (!HasMouseCapture()) return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
    if (InGeometry.IsUnderLocation(InMouseEvent.GetScreenSpacePosition())) Choose();
    return FReply::Handled().ReleaseMouseCapture();
}
