#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

class FFXDataArchive;

// Bot: One of FFX's menu textures, to cut pictures from: a header of varying length naming the format, then the pixels, the
// bottom row first. Rectangles count from the top left of the picture the right way up.
class FFXArtSheet
{
public:
    // Bot: Unset, with the reason logged, when the archive can't give a texture of that size. With bShapesOnly its
    // colours are white, to be tinted.
    static TOptional<FFXArtSheet> Read(const FFXDataArchive& Archive, const FString& Name, FIntPoint Size, bool bShapesOnly = false);

    // Bot: The brush keeps the sheet's texture alive, so hold it in a property. Half a pixel is left off each side, so a
    // neighbour in the sheet doesn't bleed into the edge.
    FSlateBrush Cut(const FIntRect& Rect) const { return Cut(Rect, 0.5f); }

    // Bot: For a picture with empty pixels around it.
    FSlateBrush CutWhole(const FIntRect& Rect) const { return Cut(Rect, 0.0f); }
    FSlateBrush Whole() const { return Cut(FIntRect(FIntPoint::ZeroValue, Size)); }

private:
    FFXArtSheet(UTexture2D& InTexture, FIntPoint InSize) : Texture(&InTexture), Size(InSize) {}

    FSlateBrush Cut(const FIntRect& Rect, float Inset) const;

    TStrongObjectPtr<UTexture2D> Texture;
    FIntPoint Size;
};
