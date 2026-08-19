#include "PostProcess/FFXScreenFilterChannel.h"

void FFXScreenFilterChannel::Open()
{
    Channel.Open(FFX_SCREEN_FILTER_MEMORY_NAME, FFX_SCREEN_FILTER_MEMORY_SIZE, false);
}

void FFXScreenFilterChannel::Close()
{
    Channel.Close();
}

void FFXScreenFilterChannel::Poll(TArray<FFXScreenFilter>& OutFilters)
{
    OutFilters.Reset();

    if (!Channel.IsOpen())
        return;

    const uint32 WriteCount = Channel.ReadUInt32(FFXScreenFilterOffsets::WriteCount);

    // Filters published before we connected are history, not something to replay.
    if (!bPrimed)
    {
        bPrimed = true;
        LastWriteCount = WriteCount;
        return;
    }

    if (WriteCount == LastWriteCount)
        return;

    // Anything older than the ring has already been overwritten.
    const uint32 Oldest = WriteCount > FFX_SCREEN_FILTER_CAPACITY ? WriteCount - FFX_SCREEN_FILTER_CAPACITY : 0;

    for (uint32 Index = FMath::Max(LastWriteCount, Oldest); Index < WriteCount; ++Index)
        OutFilters.Add(ReadRecord(Index % FFX_SCREEN_FILTER_CAPACITY));

    LastWriteCount = WriteCount;
}

FFXScreenFilter FFXScreenFilterChannel::ReadRecord(uint32 Index) const
{
    const int32 At = FFXScreenFilterOffsets::Records + Index * FFXScreenFilterOffsets::RecordStride;

    FFXScreenFilter Filter;
    Filter.Mode     = static_cast<EFFXScreenFilterMode>(Channel.ReadByte(At + 0));
    Filter.bEnded   = Channel.ReadByte(At + 1) != 0;
    Filter.Duration = Channel.ReadInt16(At + 2);
    return Filter;
}
