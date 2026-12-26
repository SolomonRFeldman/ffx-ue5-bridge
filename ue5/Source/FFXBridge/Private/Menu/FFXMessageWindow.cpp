#include "Menu/FFXMessageWindow.h"

#include "Art/FFXMenuArt.h"
#include "Art/FFXMenuFont.h"
#include "Art/FFXMenuMotion.h"
#include "Art/FFXMenuPainter.h"
#include "Art/FFXTextStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Menu/FFXDrawing.h"
#include "Menu/FFXMenuPage.h"
#include "Menu/FFXWindow.h"

namespace
{
    // Bot: On the menus' page: its right end is the prompts' and it covers their lowest row.
    constexpr float MessageRight = 2483.0f;
    constexpr float MessageBottom = 1384.0f;
    constexpr float MessageHeight = 84.0f;
    constexpr float WidestMessage = 2406.0f;
    constexpr float MessageMargin = 48.0f;
    constexpr float MessageBorder = 9.0f;

    constexpr float MessageTextSize = 0.75f;
    constexpr double SecondsShown = 3.2;
}

void UFFXMessageWindow::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    SetVisibility(ESlateVisibility::HitTestInvisible);
    WidgetTree->RootWidget = UFFXDrawing::Make(*this, UFFXDrawing::FDraw::CreateUObject(this, &UFFXMessageWindow::Draw));
}

void UFFXMessageWindow::PlaceIn(UCanvasPanel& Page)
{
    FFXMenuPage::Place(Page, *this, FVector2D::ZeroVector, FFXMenuPage::Size);
}

void UFFXMessageWindow::Show(const FText& InMessage)
{
    Message = InMessage.ToString();
    ShownAt.Reset();
}

float UFFXMessageWindow::Opened() const
{
    const double Seconds = FFXMenuMotion::Now() - *ShownAt;
    return FMath::Min(FFXMenuMotion::WindowOpened(Seconds), FFXMenuMotion::WindowOpened(SecondsShown - Seconds));
}

void UFFXMessageWindow::Draw(FFXMenuPainter& Painter)
{
    if (Message.IsEmpty()) return;
    if (!ShownAt) ShownAt = FFXMenuMotion::Now();
    const UFFXMenuArt& Art = UFFXMenuArt::Of(*this);
    const FFXTextStyle Style = FFXTextStyle::Help().Scaled(MessageTextSize);
    const float Width = FMath::Min(FFXMenuFont(Art).WidthOf(Message, Style) + MessageMargin * 2.0f, WidestMessage);
    const float OpenWidth = Width * Opened();
    if (OpenWidth <= MessageBorder * 2.0f) return;

    const float Left = MessageRight - Width;
    const float Top = MessageBottom - MessageHeight;
    FFXWindow::Draw(Painter, Art.Background, FFXMenuPainter::Box(Left, Top, OpenWidth, MessageHeight));
    Painter.PushClip(FFXMenuPainter::Box(Left + MessageBorder, Top + MessageBorder, OpenWidth - MessageBorder * 2.0f, MessageHeight - MessageBorder * 2.0f));
    Painter.Text(Message, FVector2f(Left + MessageMargin, Top + MessageHeight / 2.0f), Style, HAlign_Left, Width - MessageMargin * 2.0f);
    Painter.PopClip();
}
