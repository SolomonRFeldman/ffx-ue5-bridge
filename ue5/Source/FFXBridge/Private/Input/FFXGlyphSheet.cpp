#include "Input/FFXGlyphSheet.h"

#include "Engine/Texture2D.h"
#include "GameLaunch/FFXDataArchive.h"

namespace
{
    constexpr int64 BytesPerPixel = 4;
}

TOptional<FFXGlyphSheet> FFXGlyphSheet::Read(const FFXDataArchive& Archive, const FString& Name, FIntPoint Size)
{
    TArray64<uint8> Bytes;
    if (!Archive.Read(Name, Bytes)) return {};

    const int64 PixelBytes = Size.X * Size.Y * BytesPerPixel;
    if (Bytes.Num() < PixelBytes)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: FFX's %s is too small to be a %dx%d texture."), *Name, Size.X, Size.Y);
        return {};
    }
    Bytes.RemoveAt(0, Bytes.Num() - PixelBytes);
    return FFXGlyphSheet(MoveTemp(Bytes), Size);
}

FSlateBrush FFXGlyphSheet::Cut(const FIntRect& Rect, float Height, float Scale) const
{
    TArray64<uint8> Pixels;
    Pixels.Reserve(Rect.Area() * BytesPerPixel);
    for (int32 Y = Rect.Min.Y; Y < Rect.Max.Y; ++Y)
    {
        const int64 Row = Size.Y - 1 - Y;
        Pixels.Append(Bytes.GetData() + (Row * Size.X + Rect.Min.X) * BytesPerPixel, Rect.Width() * BytesPerPixel);
    }

    UTexture2D* Texture = UTexture2D::CreateTransient(Rect.Width(), Rect.Height(), PF_B8G8R8A8,
        MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("FFXKeyGlyph")), Pixels);
    Texture->Filter = TF_Bilinear;
    Texture->AddressX = TA_Clamp;
    Texture->AddressY = TA_Clamp;
    Texture->LODGroup = TEXTUREGROUP_UI;
    Texture->NeverStream = true;
    Texture->UpdateResource();

    FSlateBrush Brush;
    Brush.SetResourceObject(Texture);
    Brush.DrawAs = ESlateBrushDrawType::Image;
    Brush.ImageSize = FVector2f(Rect.Size()) * FMath::Min(Scale, Height / Rect.Height());
    return Brush;
}
