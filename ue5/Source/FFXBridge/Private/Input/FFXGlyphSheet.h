#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"

class FFXDataArchive;

// Bot: One of FFX's menu textures, to cut pictures from: a header of varying length, then uncompressed BGRA pixels, the
// bottom row first. Rectangles count from the top left of the picture the right way up.
class FFXGlyphSheet
{
public:
    // Bot: Unset, with the reason logged, when the archive can't give a texture of that size.
    static TOptional<FFXGlyphSheet> Read(const FFXDataArchive& Archive, const FString& Name, FIntPoint Size);

    // Bot: Drawn at most Height tall, and never larger than the sheet's own pixels times Scale.
    FSlateBrush Cut(const FIntRect& Rect, float Height, float Scale = 1.0f) const;

private:
    FFXGlyphSheet(TArray64<uint8> InBytes, FIntPoint InSize) : Bytes(MoveTemp(InBytes)), Size(InSize) {}

    TArray64<uint8> Bytes;
    FIntPoint Size;
};
