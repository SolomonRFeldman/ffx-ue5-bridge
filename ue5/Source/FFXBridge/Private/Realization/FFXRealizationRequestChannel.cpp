#include "Realization/FFXRealizationRequestChannel.h"

namespace
{
    const TCHAR* RealizationRequestChannelName = TEXT("FFX_UE5_RealizationRequests");

    constexpr int32 RequestOffVersion = 0;
    constexpr int32 RequestOffCount   = 4;
    constexpr int32 RequestOffIds     = 8;
    constexpr int32 MaxRequestedModels = 1024;
    constexpr int32 RequestChannelSize = RequestOffIds + MaxRequestedModels * sizeof(uint16);
}

bool FFXRealizationRequestChannel::Publish(const TArray<uint16>& ModelIds)
{
    if (!Channel.IsOpen() && !Channel.Open(RealizationRequestChannelName, RequestChannelSize, true))
    {
        UE_LOG(LogTemp, Error, TEXT("[realized] can't open %s; the mod won't stream realized models"), RealizationRequestChannelName);
        return false;
    }

    if (ModelIds.Num() > MaxRequestedModels)
    {
        UE_LOG(LogTemp, Error, TEXT("[realized] %d models realized at once; the channel holds %d, so the rest stay unrealized"),
               ModelIds.Num(), MaxRequestedModels);
    }
    const int32 Count = FMath::Min(ModelIds.Num(), MaxRequestedModels);

    // Bot: The reader retries while the version is odd or changes under it, so writes need no lock.
    if (Version == 0) Version = (Channel.ReadUInt32(RequestOffVersion) + 1) & ~1u;
    Channel.WriteUInt32(RequestOffVersion, Version + 1);

    Channel.WriteUInt32(RequestOffCount, static_cast<uint32>(Count));
    for (int32 Index = 0; Index < Count; ++Index) Channel.WriteUInt16(RequestOffIds + Index * sizeof(uint16), ModelIds[Index]);

    Version += 2;
    Channel.WriteUInt32(RequestOffVersion, Version);
    return true;
}
