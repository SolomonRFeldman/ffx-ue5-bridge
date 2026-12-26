#include "Sync/FFXEarlyFrameChannel.h"

namespace
{
    // Bot: Layout matches EarlyFrameChannel in the mod.
    const TCHAR*    EarlyFrameChannelName           = TEXT("FFX_UE5_EarlyFrame");
    constexpr int32 EarlyFrameSectionSize = 256;
    constexpr int32 EarlyFrameOffSerial             = 0;
    constexpr int32 OffStep               = 4;
    constexpr int32 OffFrameId            = 8;
    constexpr int32 OffFlags              = 12;
    constexpr int32 OffBlock              = 16;

    constexpr uint32 FlagHasCamera = 1u << 0;
    constexpr uint32 FlagSkipped   = 1u << 1;

    constexpr int32 EarlyFrameTearRetries = 4;
}

bool FFXEarlyFrameChannel::TryRead(FFFXEarlyFrame& Out)
{
    if (!Channel.IsOpen() && !Channel.Open(EarlyFrameChannelName, EarlyFrameSectionSize, false)) return false;

    for (int32 Attempt = 0; Attempt < EarlyFrameTearRetries; ++Attempt)
    {
        const uint32 Before = Channel.ReadUInt32(EarlyFrameOffSerial);
        if (Before == 0 || (Before & 1u) != 0) continue;

        Out.Step = Channel.ReadUInt32(OffStep);
        Out.FrameId = Channel.ReadUInt32(OffFrameId);
        const uint32 Flags = Channel.ReadUInt32(OffFlags);
        Out.bSkipped = (Flags & FlagSkipped) != 0;
        Out.bHasCamera = (Flags & FlagHasCamera) != 0;
        Channel.ReadBytes(OffBlock, reinterpret_cast<uint8*>(Out.CameraBlock), sizeof(Out.CameraBlock));

        if (Channel.ReadUInt32(EarlyFrameOffSerial) == Before) return true;
    }
    return false;
}
