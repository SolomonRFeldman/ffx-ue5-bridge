#include "Lighting/FFXRoomShadeChannel.h"

namespace
{
    // Bot: Layout matches RoomShadeChannel in the mod.
    const TCHAR*    ShadeChannelName  = TEXT("FFX_UE5_RoomShade");
    constexpr int32 ShadeCapacity     = 20000;
    constexpr int32 ShadeOffSerial    = 0;
    constexpr int32 ShadeOffCount     = 4;
    constexpr int32 OffTriangles = 16;
    constexpr int32 TriangleSize = 48;
    constexpr int32 OffLit       = 36;
    constexpr int32 ShadeSectionSize  = OffTriangles + ShadeCapacity * TriangleSize;

    constexpr int32 ShadeTearRetries = 4;
}

bool FFXRoomShadeChannel::TryReadChanged(TArray<FFFXShadedTriangle>& Out)
{
    if (!Channel.IsOpen() && !Channel.Open(ShadeChannelName, ShadeSectionSize, false)) return false;

    for (int32 Attempt = 0; Attempt < ShadeTearRetries; ++Attempt)
    {
        const uint32 Before = Channel.ReadUInt32(ShadeOffSerial);
        if (Before == ReadSerial) return false;
        if (Before == 0 || (Before & 1u) != 0) continue;

        const int32 Count = static_cast<int32>(FMath::Min<uint32>(Channel.ReadUInt32(ShadeOffCount), ShadeCapacity));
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

        if (Channel.ReadUInt32(ShadeOffSerial) != Before) continue;
        ReadSerial = Before;
        return true;
    }
    return false;
}

FVector FFXRoomShadeChannel::ReadVector(int32 Offset) const
{
    return FVector(Channel.ReadFloat(Offset), Channel.ReadFloat(Offset + 4), Channel.ReadFloat(Offset + 8));
}
