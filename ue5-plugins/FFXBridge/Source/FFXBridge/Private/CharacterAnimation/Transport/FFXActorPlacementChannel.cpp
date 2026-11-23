#include "CharacterAnimation/Transport/FFXActorPlacementChannel.h"

namespace
{
    const TCHAR*     PlacementAnchorName    = TEXT("FFX_UE5_ActorPlacement");
    constexpr uint32 PlacementLayoutVersion = 3;

    constexpr int32 OffPlacementFrameId    = 0;
    constexpr int32 OffPlacementActorCount = 4;
    constexpr int32 OffSlots               = 16;

    // Bot: The mod's ActorPlacement struct.
    constexpr int32 PlacementSize    = 68;
    constexpr int32 PlacementModelId = 0;
    constexpr int32 PlacementFlags   = 2;
    constexpr int32 PlacementMatrix  = 4;

    constexpr uint8 FlagEnabled = 1 << 0;
    constexpr uint8 FlagDrawn   = 1 << 1;
}

FFXActorPlacementChannel::FFXActorPlacementChannel()
    : Section(PlacementAnchorName, PlacementLayoutVersion)
{
}

bool FFXActorPlacementChannel::ReadFrame(uint32 FrameId, TArray<FFFXActorPlacement>& Out) const
{
    const FFXSharedMemoryChannel& Records = Section.Current();
    if (!Records.IsOpen() || Records.ReadUInt32(OffPlacementFrameId) != FrameId) return false;

    Out.SetNum(static_cast<int32>(Records.ReadUInt32(OffPlacementActorCount)));
    for (int32 Slot = 0; Slot < Out.Num(); ++Slot)
    {
        const int32 At = OffSlots + Slot * PlacementSize;
        const uint8 Flags = Records.ReadByte(At + PlacementFlags);

        float Matrix[16];
        Records.ReadBytes(At + PlacementMatrix, reinterpret_cast<uint8*>(Matrix), sizeof(Matrix));

        FFFXActorPlacement& Placement = Out[Slot];
        Placement.ModelId  = Records.ReadUInt16(At + PlacementModelId);
        Placement.bEnabled = (Flags & FlagEnabled) != 0;
        Placement.bDrawn   = (Flags & FlagDrawn) != 0;
        for (int32 Row = 0; Row < 4; ++Row)
        {
            for (int32 Column = 0; Column < 4; ++Column) Placement.RenderMatrix.M[Row][Column] = Matrix[Row * 4 + Column];
        }
    }
    return true;
}
