#include "SceneCapture/FFXCameraLatchChannel.h"

namespace
{
    const TCHAR* ChannelName = TEXT("FFX_UE5_CameraLatch");

    constexpr int32 TearRetries = 4;
}

bool FFXCameraLatchChannel::TryReadNewer(float (&OutBlock)[BlockFloats])
{
    if (!bOpenAttempted)
    {
        bOpenAttempted = true;
        Channel.Open(ChannelName, Size, false);
    }
    if (!Channel.IsOpen())
    {
        return false;
    }

    for (int32 Attempt = 0; Attempt < TearRetries; ++Attempt)
    {
        const uint32 Before = Channel.ReadUInt32(OffSerial);
        if ((Before & 1u) != 0)
        {
            continue;
        }

        const uint32 FrameId = Channel.ReadUInt32(OffFrameId);
        if (FrameId == LastFrameId)
        {
            return false;
        }

        Channel.ReadBytes(OffBlock, reinterpret_cast<uint8*>(OutBlock), BlockFloats * sizeof(float));
        if (Channel.ReadUInt32(OffSerial) != Before)
        {
            continue;
        }

        LastFrameId = FrameId;
        return true;
    }
    return false;
}
