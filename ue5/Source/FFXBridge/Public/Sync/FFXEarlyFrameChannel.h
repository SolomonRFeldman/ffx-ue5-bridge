#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: One game update as the mod's EarlyFrameChannel published it as the update ended, before FFX drew it.
struct FFFXEarlyFrame
{
    static constexpr int32 BlockFloats = 48;

    uint32 Step = 0;
    uint32 FrameId = 0;
    bool bHasCamera = false;
    // Bot: FFX ran no update in the step, as while paused, so there is no new frame to show.
    bool bSkipped = false;
    float CameraBlock[BlockFloats] = {};
};

// Bot: Reads FFX_UE5_EarlyFrame: the gate's step count at the end of FFX's update, the update's
// frameId (the one its mirror pixels are stamped with), and its camera in the cb0 block layout.
class FFXBRIDGE_API FFXEarlyFrameChannel
{
public:
    bool TryRead(FFFXEarlyFrame& Out);

private:
    FFXSharedMemoryChannel Channel;
};
