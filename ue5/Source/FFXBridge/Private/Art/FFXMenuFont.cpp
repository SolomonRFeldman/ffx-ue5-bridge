#include "Art/FFXMenuFont.h"

#include "Art/FFXMenuArt.h"
#include "Art/FFXTextStyle.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"

float FFXMenuFont::CapitalHeight(const FFXTextStyle& Style)
{
    return (CapitalsBottom - CapitalsTop) * Style.Scale.Y;
}

FSlateFontInfo FFXMenuFont::EngineFont(const FFXTextStyle& Style)
{
    // Bot: Points for capitals as tall as FFX's.
    constexpr float PointsPerPixelOfCapital = 1.055f;
    return FCoreStyle::GetDefaultFontStyle("Regular", CapitalHeight(Style) * PointsPerPixelOfCapital);
}

int32 FFXMenuFont::LetterOf(TCHAR Character)
{
    // Bot: ASCII's order but for the digits, which come first, and @, which is missing.
    if (Character < TEXT(' ') || Character > TEXT('~') || Character == TEXT('@')) return INDEX_NONE;
    if (Character < TEXT('0')) return Character - TEXT(' ') + 10;
    if (Character <= TEXT('9')) return Character - TEXT('0');
    return Character - TEXT(' ') - (Character > TEXT('@') ? 1 : 0);
}

bool FFXMenuFont::HasEvery(const FString& Text) const
{
    if (Art.Letters.IsEmpty() || Art.Shadows.IsEmpty()) return false;
    for (const TCHAR Each : Text)
    {
        if (LetterOf(Each) == INDEX_NONE) return false;
    }
    return true;
}

FString FFXMenuFont::Shortened(const FString& Text, const FFXTextStyle& Style, float MaxWidth) const
{
    if (WidthOf(Text, Style) <= MaxWidth) return Text;
    int32 End = Text.Len();
    FString Shown;
    do
    {
        End = Text.Left(End).Find(TEXT(" "), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
        if (End == INDEX_NONE) return Text;
        Shown = Text.Left(End);
        while (Shown.EndsWith(TEXT(".")) || Shown.EndsWith(TEXT(","))) Shown.LeftChopInline(1);
        Shown += TEXT("...");
    }
    while (WidthOf(Shown, Style) > MaxWidth);
    return Shown;
}

float FFXMenuFont::WidthOf(TCHAR Character, const FFXTextStyle& Style) const
{
    return Art.LetterWidths[LetterOf(Character)] * Style.Scale.X + Style.Tracking;
}

float FFXMenuFont::WidthOf(const FString& Text, const FFXTextStyle& Style) const
{
    if (Text.IsEmpty()) return 0.0f;
    if (!HasEvery(Text)) return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, EngineFont(Style)).X;

    float Width = -Style.Tracking;
    for (const TCHAR Each : Text) Width += WidthOf(Each, Style);
    return Width;
}
