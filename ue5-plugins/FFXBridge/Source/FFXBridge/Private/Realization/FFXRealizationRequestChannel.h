#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: Tells the mod which models UE5 realizes, read by its RealizationRequestChannel.cs: seqlock version (odd while
// writing), u32 model count, then that many u16 model ids. Republished whole on every change.
class FFXRealizationRequestChannel
{
public:
    bool Publish(const TArray<uint16>& ModelIds);

private:
    FFXSharedMemoryChannel Channel;
    uint32 Version = 0;
};
