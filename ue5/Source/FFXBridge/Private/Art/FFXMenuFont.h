#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

class UFFXMenuArt;
struct FFXTextStyle;

// Bot: Measures text in FFX's font, or in the engine's where FFX's lacks one of its characters.
class FFXMenuFont
{
public:
    explicit FFXMenuFont(const UFFXMenuArt& InArt) : Art(InArt) {}

    // Bot: The rows of a letter's cell that its capitals fill, and the cell's height.
    static constexpr float CapitalsTop = 16.0f;
    static constexpr float CapitalsBottom = 62.0f;
    static constexpr float CellHeight = 79.0f;

    // Bot: The empty columns kept left of a letter, whose ink starts at its cell's edge: without them the edge falls between
    // screen pixels and the letter loses part of its side.
    static constexpr int32 LetterMargin = 2;

    // Bot: The sheets its letters are on, which take them in turn.
    static constexpr int32 SheetCount = 2;

    static float CapitalHeight(const FFXTextStyle& Style);
    static FSlateFontInfo EngineFont(const FFXTextStyle& Style);

    bool HasEvery(const FString& Text) const;
    float WidthOf(TCHAR Character, const FFXTextStyle& Style) const;
    float WidthOf(const FString& Text, const FFXTextStyle& Style) const;

    // Bot: Cut after a word, ending in dots, where it is wider than MaxWidth.
    FString Shortened(const FString& Text, const FFXTextStyle& Style, float MaxWidth) const;

    // Bot: Where the font holds a character, or INDEX_NONE.
    static int32 LetterOf(TCHAR Character);

private:
    const UFFXMenuArt& Art;
};
