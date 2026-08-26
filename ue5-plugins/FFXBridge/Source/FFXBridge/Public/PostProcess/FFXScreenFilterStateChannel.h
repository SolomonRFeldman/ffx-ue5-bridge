#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"
#include "PostProcess/FFXScreenFilterState.h"

// Bot: Reads the per-frame filter state the mod publishes alongside the mirror's pixels. Falls back
// to the newest record when the requested frame is not in the ring.
class FFXBRIDGE_API FFXScreenFilterStateChannel
{
public:
    void Open();
    void Close();
    bool TryGet(uint32 FrameId, FFXScreenFilterFrame& Out) const;

private:
    FFXScreenFilterFrame ReadRecord(uint32 Index) const;

    FFXSharedMemoryChannel Channel;
};

constexpr TCHAR FFX_FILTER_STATE_MEMORY_NAME[] = TEXT("FFX_UE5_ScreenFilterState");
constexpr int32 FFX_FILTER_STATE_MEMORY_SIZE = 2048;
constexpr uint32 FFX_FILTER_STATE_CAPACITY = 16;

namespace FFXFilterStateOffsets
{
    constexpr int32 WriteCount   = 0;
    constexpr int32 Records      = 16;
    constexpr int32 RecordStride = 64;
    constexpr int32 SlotStride   = 10;
    constexpr int32 Slots        = 4;
    constexpr int32 Composited   = 54;
}
