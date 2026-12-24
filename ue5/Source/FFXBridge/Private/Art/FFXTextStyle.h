#pragma once

#include "CoreMinimal.h"

// Bot: How FFX's font is drawn, on a 2560x1440 screen: its letters shade from Top to Bottom, over a shadow down and to the
// right, or an outline.
struct FFXTextStyle
{
    // Bot: Of the font's own cells.
    FVector2f Scale = FVector2f(0.683f, 0.63f);
    float Tracking = 3.9f;
    FColor Top = FColor(223, 223, 223);
    FColor Bottom = FColor(183, 183, 183);
    FColor Shadow = FColor(16, 16, 16);
    bool bOutlined = false;

    // Bot: As in FFX's item list.
    static FFXTextStyle List() { return {}; }

    // Bot: As in FFX's help line.
    static FFXTextStyle Help()
    {
        FFXTextStyle Style;
        Style.bOutlined = true;
        return Style;
    }

    // Bot: As on FFX's title screen.
    static FFXTextStyle Title()
    {
        FFXTextStyle Style;
        Style.Scale = FVector2f(0.848f, 0.848f);
        Style.Tracking = 4.24f;
        Style.Top = FColor::White;
        Style.Bottom = FColor(150, 155, 170);
        Style.Shadow = FColor(8, 12, 20);
        Style.bOutlined = true;
        return Style;
    }

    FFXTextStyle Scaled(float Factor) const
    {
        FFXTextStyle Style = *this;
        Style.Scale *= Factor;
        Style.Tracking *= Factor;
        return Style;
    }

    FFXTextStyle Unavailable() const
    {
        FFXTextStyle Style = *this;
        Style.Top = FColor(138, 138, 138);
        Style.Bottom = FColor(113, 113, 113);
        return Style;
    }
};
