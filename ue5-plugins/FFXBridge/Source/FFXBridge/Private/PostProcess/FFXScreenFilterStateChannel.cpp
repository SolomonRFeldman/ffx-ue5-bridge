#include "PostProcess/FFXScreenFilterStateChannel.h"

void FFXScreenFilterStateChannel::Open()
{
    Channel.Open(FFX_FILTER_STATE_MEMORY_NAME, FFX_FILTER_STATE_MEMORY_SIZE, false);
}

void FFXScreenFilterStateChannel::Close()
{
    Channel.Close();
}

FFXScreenFilterFrame FFXScreenFilterStateChannel::ReadRecord(uint32 Index) const
{
    const int32 At = FFXFilterStateOffsets::Records + Index * FFXFilterStateOffsets::RecordStride;

    FFXScreenFilterFrame Frame;
    Frame.bValid      = true;
    Frame.FrameId     = Channel.ReadUInt32(At);
    Frame.FilterDraws = Channel.ReadByte(At + FFXFilterStateOffsets::FilterDraws);
    Frame.CoverColour = FLinearColor(
        Channel.ReadFloat(At + FFXFilterStateOffsets::CoverColour + 0),
        Channel.ReadFloat(At + FFXFilterStateOffsets::CoverColour + 4),
        Channel.ReadFloat(At + FFXFilterStateOffsets::CoverColour + 8),
        Channel.ReadFloat(At + FFXFilterStateOffsets::CoverColour + 12));

    for (int32 Slot = 0; Slot < FFXScreenFilterFrame::SlotCount; ++Slot)
    {
        const int32 SlotAt = At + FFXFilterStateOffsets::Slots + Slot * FFXFilterStateOffsets::SlotStride;

        FFXScreenFilterSlotState& Out = Frame.Slots[Slot];
        Out.Mode     = static_cast<EFFXScreenFilterMode>(Channel.ReadByte(SlotAt + 0));
        Out.bActive  = Channel.ReadByte(SlotAt + 1) != 0;
        Out.Duration   = Channel.ReadInt16(SlotAt + 6);
        Out.FramesLeft = Channel.ReadInt16(SlotAt + 8);
        Out.Target     = Channel.ReadInt16(SlotAt + 10);
        Out.Step       = Channel.ReadInt16(SlotAt + 12);
        Out.Colour = FLinearColor(
            Channel.ReadByte(SlotAt + 2) / 128.0f,
            Channel.ReadByte(SlotAt + 3) / 128.0f,
            Channel.ReadByte(SlotAt + 4) / 128.0f,
            1.0f);
    }

    return Frame;
}

bool FFXScreenFilterStateChannel::TryGet(uint32 FrameId, FFXScreenFilterFrame& Out) const
{
    if (!Channel.IsOpen()) return false;

    const uint32 WriteCount = Channel.ReadUInt32(FFXFilterStateOffsets::WriteCount);
    if (WriteCount == 0) return false;

    const uint32 Available = FMath::Min(WriteCount, FFX_FILTER_STATE_CAPACITY);

    for (uint32 Back = 0; Back < Available; ++Back)
    {
        const FFXScreenFilterFrame Frame = ReadRecord((WriteCount - 1 - Back) % FFX_FILTER_STATE_CAPACITY);

        if (Frame.FrameId == FrameId)
        {
            Out = Frame;
            return true;
        }
    }

    Out = ReadRecord((WriteCount - 1) % FFX_FILTER_STATE_CAPACITY);
    return true;
}
