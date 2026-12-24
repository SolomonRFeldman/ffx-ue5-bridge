#include "Menu/FFXMenuOption.h"

#include "Art/FFXMenuArt.h"
#include "Art/FFXMenuPainter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Menu/FFXDrawing.h"
#include "Menu/FFXKeyGlyph.h"
#include "Menu/FFXMenuMotion.h"
#include "Menu/FFXMenuSounds.h"
#include "Menu/FFXText.h"

namespace
{
    const FVector2f BarSize(853.0f, 104.0f);
    constexpr float BarLabelLeft = 240.0f;
    const FFXFade BarFade{200.0f, 293.0f, true};
    const FColor BarTint(255, 255, 255, 230);
    const FVector2f CenteredSize(320.0f, 80.0f);
    const FVector2f BarCursorSize(104.0f, 71.0f);
    const FVector2f CenteredCursorSize(93.0f, 64.0f);
    constexpr float OptionCursorGap = 24.0f;
    // Bot: Takes a bar from beyond the screen's edge.
    constexpr float SlideDistance = 1100.0f;
}

void UFFXMenuOption::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    Art = &UFFXMenuArt::Of(*this);
    LabelText = UFFXText::Make(*this, FFXTextStyle::Title());
    Glyph = CreateWidget<UFFXKeyGlyph>(this, UFFXKeyGlyph::StaticClass());

    Line = WidgetTree->ConstructWidget<UHorizontalBox>();
    UHorizontalBoxSlot* GlyphSlot = Line->AddChildToHorizontalBox(Glyph);
    GlyphSlot->SetVerticalAlignment(VAlign_Center);
    GlyphSlot->SetPadding(FMargin(0.0f, 0.0f, 16.0f, 0.0f));
    Line->AddChildToHorizontalBox(LabelText)->SetVerticalAlignment(VAlign_Center);

    Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetWidthOverride(BarSize.X);
    Box->SetHeightOverride(BarSize.Y);
    UOverlay* Layers = WidgetTree->ConstructWidget<UOverlay>();
    UOverlaySlot* DrawingSlot = Layers->AddChildToOverlay(UFFXDrawing::Make(*this, UFFXDrawing::FDraw::CreateUObject(this, &UFFXMenuOption::Draw)));
    DrawingSlot->SetHorizontalAlignment(HAlign_Fill);
    DrawingSlot->SetVerticalAlignment(VAlign_Fill);
    UOverlaySlot* LineSlot = Layers->AddChildToOverlay(Line);
    LineSlot->SetVerticalAlignment(VAlign_Center);
    LineSlot->SetPadding(FMargin(BarLabelLeft, 0.0f, 0.0f, 0.0f));
    Box->SetContent(Layers);
    WidgetTree->RootWidget = Box;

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
    bCentered = true;
    LabelText->SetStyle(FFXTextStyle::Help());
    Box->SetWidthOverride(CenteredSize.X);
    Box->SetHeightOverride(CenteredSize.Y);
    UOverlaySlot* LineSlot = Cast<UOverlaySlot>(Line->Slot);
    LineSlot->SetHorizontalAlignment(HAlign_Center);
    LineSlot->SetPadding(FMargin(0.0f));
}

void UFFXMenuOption::SetKey(const FKey& Key)
{
    Glyph->SetKey(Key);
}

void UFFXMenuOption::SetCursorShown(bool bShown)
{
    bCursorShown = bShown;
}

void UFFXMenuOption::SlideIn(int32 Order)
{
    SlideStart = FFXMenuMotion::Now();
    SlideOrder = Order;
    SetRenderTranslation(FVector2D(-SlideDistance, 0.0));
}

void UFFXMenuOption::Choose()
{
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Confirm);
    OnChosen.ExecuteIfBound();
}

void UFFXMenuOption::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (!SlideStart) return;
    const float Left = FFXMenuMotion::SlideLeft(FFXMenuMotion::Now() - *SlideStart, SlideOrder);
    SetRenderTranslation(FVector2D(-SlideDistance * Left, 0.0));
    if (Left <= 0.0f) SlideStart.Reset();
}

void UFFXMenuOption::Draw(FFXMenuPainter& Painter) const
{
    const FVector2f Size = Painter.Size();
    if (!bCentered) Painter.Picture(Art->TitleBar, FFXMenuPainter::Box(0.0f, 0.0f, Size.X, Size.Y), BarTint, BarFade);

    // Bot: FFX's cursor too waits until its list has arrived.
    if (bInFocusPath && bCursorShown && !SlideStart)
    {
        const float LabelLeft = bCentered ? (Size.X - Line->GetDesiredSize().X) / 2.0f : BarLabelLeft;
        const FVector2f CursorSize = bCentered ? CenteredCursorSize : BarCursorSize;
        const float Left = LabelLeft - OptionCursorGap - CursorSize.X + FFXMenuMotion::CursorSway();
        Painter.Picture(Art->Cursor, FFXMenuPainter::Box(Left, (Size.Y - CursorSize.Y) / 2.0f, CursorSize.X, CursorSize.Y));
    }
}

void UFFXMenuOption::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
    Super::NativeOnAddedToFocusPath(InFocusEvent);
    bInFocusPath = true;
    if (InFocusEvent.GetCause() == EFocusCause::Navigation) UFFXMenuSounds::Play(*this, EFFXMenuSound::Move);
}

void UFFXMenuOption::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
    Super::NativeOnRemovedFromFocusPath(InFocusEvent);
    bInFocusPath = false;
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
