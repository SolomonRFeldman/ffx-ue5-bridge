#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: Reads the camera block the mod publishes over shared memory at Present. The serial brackets the
// payload; a torn write is retried, never returned. Newness is tracked per reader.
class FFXBRIDGE_API FFXCameraLatchChannel
{
public:
    static constexpr int32 BlockFloats = 48;

    bool TryReadNewer(float (&OutBlock)[BlockFloats]);

    uint32 GetLastFrameId() const { return LastFrameId; }

private:
    static constexpr int32 Size       = 256;
    static constexpr int32 OffSerial  = 0;
    static constexpr int32 OffFrameId = 4;
    static constexpr int32 OffBlock   = 8;

    FFXSharedMemoryChannel Channel;
    bool   bOpenAttempted = false;
    uint32 LastFrameId    = 0;
};
