#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"
#include "PostProcess/FFXScreenFilter.h"

// Reads the filters the mod's PostProcess/ScreenFilterModule.cs publishes. Records are a ring, so
// several filters starting on one FFX frame all arrive.
class FFXBRIDGE_API FFXScreenFilterChannel
{
public:
    void Open();
    void Close();

    // Fills OutFilters with everything published since the last poll, oldest first.
    void Poll(TArray<FFXScreenFilter>& OutFilters);

private:
    FFXScreenFilter ReadRecord(uint32 Index) const;

    FFXSharedMemoryChannel Channel;
    uint32 LastWriteCount = 0;
    bool bPrimed = false;
};

constexpr TCHAR FFX_SCREEN_FILTER_MEMORY_NAME[] = TEXT("FFX_UE5_ScreenFilters");
constexpr int32 FFX_SCREEN_FILTER_MEMORY_SIZE = 64;
constexpr uint32 FFX_SCREEN_FILTER_CAPACITY = 8;

namespace FFXScreenFilterOffsets
{
    constexpr int32 WriteCount   = 0;
    constexpr int32 Records      = 4;
    constexpr int32 RecordStride = 4;
}
