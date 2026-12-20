#include "Lighting/FFXRoomShadeChannel.h"

namespace
{
    // Bot: Layout matches RoomShadeChannel in the mod.
    const TCHAR*    ChannelName  = TEXT("FFX_UE5_RoomShade");
    constexpr int32 Capacity     = 20000;
    constexpr int32 OffSerial    = 0;
    constexpr int32 OffCount     = 4;
    constexpr int32 OffTriangles = 16;
    constexpr int32 TriangleSize = 48;
    constexpr int32 OffLit       = 36;
    constexpr int32 SectionSize  = OffTriangles + Capacity * TriangleSize;

    constexpr int32 TearRetries = 4;
}

bool FFXRoomShadeChannel::TryReadChanged(TArray<FFFXShadedTriangle>& Out)
{
    if (!Channel.IsOpen() && !Channel.Open(ChannelName, SectionSize, false)) return false;

    for (int32 Attempt = 0; Attempt < TearRetries; ++Attempt)
    {
        const uint32 Before = Channel.ReadUInt32(OffSerial);
        if (Before == ReadSerial) return false;
        if (Before == 0 || (Before & 1u) != 0) continue;

        const int32 Count = static_cast<int32>(FMath::Min<uint32>(Channel.ReadUInt32(OffCount), Capacity));
        Out.SetNum(Count);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const int32 At = OffTriangles + Index * TriangleSize;
            FFFXShadedTriangle& Triangle = Out[Index];
            for (int32 Corner = 0; Corner < 3; ++Corner)
            {
                Triangle.FieldCorners[Corner] = ReadVector(At + Corner * 12);
                Triangle.Lit[Corner] = Channel.ReadFloat(At + OffLit + Corner * 4);
            }
        }

        if (Channel.ReadUInt32(OffSerial) != Before) continue;
        ReadSerial = Before;
        return true;
    }
    return false;
}

FVector FFXRoomShadeChannel::ReadVector(int32 Offset) const
{
    return FVector(Channel.ReadFloat(Offset), Channel.ReadFloat(Offset + 4), Channel.ReadFloat(Offset + 8));
}
