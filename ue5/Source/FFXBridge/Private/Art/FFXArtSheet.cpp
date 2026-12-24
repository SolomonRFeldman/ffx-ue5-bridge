#include "Art/FFXArtSheet.h"

#include "Engine/Texture2D.h"
#include "GameLaunch/FFXDataArchive.h"
#include "PixelFormat.h"

namespace
{
    // Bot: Longer than any of their headers.
    constexpr int64 HeaderSearchBytes = 3000;

    EPixelFormat FormatNamedIn(TConstArrayView64<uint8> Header)
    {
        const TPair<const ANSICHAR*, EPixelFormat> Formats[] = {{"ARGB8", PF_B8G8R8A8}, {"DXT1", PF_DXT1}, {"DXT5", PF_DXT5}};
        for (const TPair<const ANSICHAR*, EPixelFormat>& Each : Formats)
        {
            const int64 NameBytes = FCStringAnsi::Strlen(Each.Key) + 1;
            for (int64 Start = 0; Start + NameBytes <= Header.Num(); ++Start)
            {
                if (FMemory::Memcmp(Header.GetData() + Start, Each.Key, NameBytes) == 0) return Each.Value;
            }
        }
        return PF_Unknown;
    }

    // Bot: Each DXT5 block is 8 bytes of alpha, then two colours and which of them each pixel takes.
    void Whiten(TArrayView64<uint8> Pixels, EPixelFormat Format)
    {
        check(Format == PF_DXT5);
        constexpr uint64 AllFirstColorWhite = 0x00000000FFFFFFFF;
        for (int64 Block = 0; Block < Pixels.Num(); Block += 16) FMemory::Memcpy(&Pixels[Block + 8], &AllFirstColorWhite, 8);
    }
}

TOptional<FFXArtSheet> FFXArtSheet::Read(const FFXDataArchive& Archive, const FString& Name, FIntPoint Size, bool bShapesOnly)
{
    TArray64<uint8> Bytes;
    if (!Archive.Read(Name, Bytes)) return {};

    const TConstArrayView64<uint8> File(Bytes);
    const EPixelFormat Format = FormatNamedIn(File.Left(FMath::Min(File.Num(), HeaderSearchBytes)));
    if (Format == PF_Unknown)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: FFX's %s is in no format the menus know."), *Name);
        return {};
    }
    const FPixelFormatInfo& Info = GPixelFormats[Format];
    const int64 PixelBytes = int64(Size.X / Info.BlockSizeX) * (Size.Y / Info.BlockSizeY) * Info.BlockBytes;
    if (File.Num() < PixelBytes)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: FFX's %s is too small to be a %dx%d texture."), *Name, Size.X, Size.Y);
        return {};
    }
    const TArrayView64<uint8> Pixels = TArrayView64<uint8>(Bytes).Right(PixelBytes);
    if (bShapesOnly) Whiten(Pixels, Format);

    UTexture2D* Texture = UTexture2D::CreateTransient(Size.X, Size.Y, Format,
        MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("FFXArtSheet")), Pixels);
    Texture->Filter = TF_Bilinear;
    Texture->AddressX = TA_Clamp;
    Texture->AddressY = TA_Clamp;
    Texture->LODGroup = TEXTUREGROUP_UI;
    Texture->NeverStream = true;
    Texture->UpdateResource();
    return FFXArtSheet(*Texture, Size);
}

FSlateBrush FFXArtSheet::Cut(const FIntRect& Rect, float Inset) const
{
    FSlateBrush Brush;
    Brush.SetResourceObject(Texture.Get());
    Brush.DrawAs = ESlateBrushDrawType::Image;
    Brush.ImageSize = FVector2f(Rect.Size());
    Brush.SetUVRegion(FBox2f(
        FVector2f((Rect.Min.X + Inset) / Size.X, 1.0f - (Rect.Min.Y + Inset) / Size.Y),
        FVector2f((Rect.Max.X - Inset) / Size.X, 1.0f - (Rect.Max.Y - Inset) / Size.Y)));
    return Brush;
}
