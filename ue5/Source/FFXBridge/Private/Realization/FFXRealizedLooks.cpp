#include "Realization/FFXRealizedLooks.h"

#include "CharacterAnimation/Skeleton/FFXFxskReader.h"

namespace
{
    constexpr uint32 LookPayloadMagic   = 0x4B4C5846; // 'FXLK'
    constexpr uint16 LookPayloadVersion = 4;
}

bool FFXRealizedLookPayload::Parse(const TArray<uint8>& Bytes, uint32& OutSession, FFFXRealizedLooks& Out, FString& Error)
{
    FFXFxsk::FReader Reader{ Bytes };
    const uint32 Magic   = Reader.Read<uint32>();
    const uint16 Version = Reader.Read<uint16>();
    const uint16 Patches = Reader.Read<uint16>();

    if (Magic != LookPayloadMagic || Version != LookPayloadVersion)
    {
        Error = FString::Printf(TEXT("not an FXLK v%u payload"), LookPayloadVersion);
        return false;
    }
    if (Patches != FFFXRealizedSegmentLook::PatchCount)
    {
        Error = FString::Printf(TEXT("%u patches per segment, expected %d"), Patches, FFFXRealizedSegmentLook::PatchCount);
        return false;
    }

    Out.Reset();
    OutSession = Reader.Read<uint32>();
    const int32 SegmentCount = Reader.Read<int32>();
    for (int32 Entry = 0; Entry < SegmentCount && !Reader.bOverrun; ++Entry)
    {
        FFFXSegmentId Id;
        Id.Mesh    = Reader.Read<uint16>();
        Id.Segment = Reader.Read<uint16>();

        FFFXRealizedSegmentLook& Look = Out.Add(Id);
        Look.bHidden        = Reader.Read<int32>() != 0;
        Look.TextureId      = Reader.Read<int32>();
        Look.AlphaThreshold = Reader.Read<float>();
        Look.MaterialColour.R = Reader.Read<float>();
        Look.MaterialColour.G = Reader.Read<float>();
        Look.MaterialColour.B = Reader.Read<float>();
        Look.MaterialColour.A = Reader.Read<float>();
        Look.bBlends          = Reader.Read<int32>() != 0;

        for (FFFXTexturePatch& Patch : Look.Patches)
        {
            Patch.TextureId = Reader.Read<int32>();
            Patch.Rect.X    = Reader.Read<float>();
            Patch.Rect.Y    = Reader.Read<float>();
            Patch.Rect.Z    = Reader.Read<float>();
            Patch.Rect.W    = Reader.Read<float>();
            Patch.Weight    = Reader.Read<float>();
        }
    }

    if (Reader.bOverrun || Reader.Cursor != Bytes.Num())
    {
        Error = FString::Printf(TEXT("%d segments don't fill its %d bytes"), SegmentCount, Bytes.Num());
        return false;
    }
    return true;
}
