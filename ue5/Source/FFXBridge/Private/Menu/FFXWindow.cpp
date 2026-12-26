#include "Menu/FFXWindow.h"

#include "Art/FFXMenuPainter.h"
#include "Menu/FFXMenuPage.h"

namespace
{
    // Bot: As FFX's code draws it.
    const FColor WindowTop(69, 44, 143, 192);
    const FColor WindowBottom(38, 24, 80, 192);
    const FColor WindowShadow(26, 26, 26, 128);
    const FColor WindowStone(255, 255, 255, 128);
    constexpr float ShadowOffset = 8.0f;

    // Bot: Measured from the window's edge inward.
    struct FFrameLine
    {
        float Inset;
        float Width;
        FColor Color;
    };
    const FFrameLine FrameLines[] = {{0.0f, 1.0f, FColor(40, 36, 50, 204)}, {1.0f, 2.0f, FColor(200, 190, 220, 160)}, {7.0f, 2.0f, FColor(190, 180, 215, 96)}};
}

void FFXWindow::Draw(FFXMenuPainter& Painter, const FSlateBrush& Background, const FBox2f& Window)
{
    const FVector2f Corner = Window.Min;
    const FVector2f Size = Window.GetSize();
    Painter.Fill(Window.ShiftBy(FVector2f(ShadowOffset)), WindowShadow);

    // Bot: The menu background's stone, as large as it is there.
    FSlateBrush Stone = Background;
    const FBox2f UV = Background.GetUVRegion();
    Stone.SetUVRegion(FBox2f(UV.Min, UV.Min + UV.GetSize() * Size / FVector2f(FFXMenuPage::Size)));
    Painter.Picture(Stone, Window, WindowStone);
    Painter.Gradient(Window, WindowTop, WindowBottom);

    for (const FFrameLine& Line : FrameLines)
    {
        const float Width = Size.X - Line.Inset * 2.0f;
        const float Height = Size.Y - (Line.Inset + Line.Width) * 2.0f;
        for (const float Y : {Line.Inset, Size.Y - Line.Inset - Line.Width}) Painter.Fill(FFXMenuPainter::Box(Line.Inset, Y, Width, Line.Width).ShiftBy(Corner), Line.Color);
        for (const float X : {Line.Inset, Size.X - Line.Inset - Line.Width}) Painter.Fill(FFXMenuPainter::Box(X, Line.Inset + Line.Width, Line.Width, Height).ShiftBy(Corner), Line.Color);
    }
}
