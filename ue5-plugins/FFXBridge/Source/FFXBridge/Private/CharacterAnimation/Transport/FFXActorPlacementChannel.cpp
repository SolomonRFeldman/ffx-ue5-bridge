#include "CharacterAnimation/Transport/FFXActorPlacementChannel.h"

namespace
{
    const TCHAR*     AnchorName     = TEXT("FFX_UE5_ActorPlacement");
    constexpr uint32 LayoutVersion  = 2;
    constexpr uint32 RecordCapacity = 16;

    constexpr int32 OffWriteCount = 0;
    constexpr int32 OffActorCount = 4;
    constexpr int32 OffRecords    = 16;

    constexpr int32 RecFrameId = 0;
    constexpr int32 RecSlots   = 16;

    // Bot: The mod's ActorPlacement struct.
    constexpr int32 PlacementSize    = 68;
    constexpr int32 PlacementModelId = 0;
    constexpr int32 PlacementFlags   = 2;
    constexpr int32 PlacementMatrix  = 4;

    constexpr uint8 FlagEnabled = 1 << 0;
    constexpr uint8 FlagDrawn   = 1 << 1;

    int32 RecordStride(int32 ActorCount) { return RecSlots + ActorCount * PlacementSize; }

    bool FindIn(const FFXSharedMemoryChannel& Section, uint32 FrameId, FFXActorPlacementChannel::FRecord& Out)
    {
        if (!Section.IsOpen()) return false;

        const uint32 WriteCount = Section.ReadUInt32(OffWriteCount);
        const uint32 Available  = FMath::Min(WriteCount, RecordCapacity);
        const int32  ActorCount = static_cast<int32>(Section.ReadUInt32(OffActorCount));

        for (uint32 Back = 0; Back < Available; ++Back)
        {
            const int32 At = OffRecords + static_cast<int32>((WriteCount - 1 - Back) % RecordCapacity) * RecordStride(ActorCount);
            if (Section.ReadUInt32(At + RecFrameId) != FrameId) continue;

            Out.Section    = &Section;
            Out.At         = At;
            Out.ActorCount = ActorCount;
            return true;
        }
        return false;
    }
}

FFXActorPlacementChannel::FFXActorPlacementChannel()
    : Section(AnchorName, LayoutVersion)
{
}

bool FFXActorPlacementChannel::FindFrame(uint32 FrameId, FRecord& Out) const
{
    return FindIn(Section.Current(), FrameId, Out) || FindIn(Section.Previous(), FrameId, Out);
}

FFXActorPlacementChannel::EResult FFXActorPlacementChannel::ReadSlot(const FRecord& Record, uint32 FrameId, int32 Slot, FFFXActorPlacement& Out) const
{
    check(Slot >= 0);

    if (Slot >= Record.ActorCount) return EResult::SlotMissing;

    const FFXSharedMemoryChannel& Records = *Record.Section;
    const int32 SlotAt = Record.At + RecSlots + Slot * PlacementSize;
    const uint8 Flags  = Records.ReadByte(SlotAt + PlacementFlags);

    float Matrix[16];
    Records.ReadBytes(SlotAt + PlacementMatrix, reinterpret_cast<uint8*>(Matrix), sizeof(Matrix));

    Out.ModelId  = Records.ReadUInt16(SlotAt + PlacementModelId);
    Out.bEnabled = (Flags & FlagEnabled) != 0;
    Out.bDrawn   = (Flags & FlagDrawn) != 0;
    for (int32 Row = 0; Row < 4; ++Row)
    {
        for (int32 Column = 0; Column < 4; ++Column) Out.RenderMatrix.M[Row][Column] = Matrix[Row * 4 + Column];
    }

    // Bot: The mod zeroes a record's stamp before rewriting it, so a changed stamp means it was lapped mid-read.
    FPlatformMisc::MemoryBarrier();
    return Records.ReadUInt32(Record.At + RecFrameId) == FrameId ? EResult::Found : EResult::FrameMissing;
}

FFXActorPlacementChannel::EResult FFXActorPlacementChannel::TryGet(uint32 FrameId, int32 Slot, FFFXActorPlacement& Out) const
{
    FRecord Record;
    return FindFrame(FrameId, Record) ? ReadSlot(Record, FrameId, Slot, Out) : EResult::FrameMissing;
}
