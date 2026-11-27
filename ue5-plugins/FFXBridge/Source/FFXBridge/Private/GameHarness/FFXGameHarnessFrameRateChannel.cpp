#include "GameHarness/FFXGameHarnessFrameRateChannel.h"

#include "Misc/DateTime.h"

bool FFXGameHarnessFrameRateChannel::Open()
{
    if (!Channel.Open(Name, Size, true)) return false;

    Channel.WriteUInt32(OffLayoutVersion, LayoutVersion);
    return true;
}

void FFXGameHarnessFrameRateChannel::Publish(float FramesPerSecond, float ShortestFrameMs, float LongestFrameMs)
{
    Channel.WriteFloat(OffFramesPerSecond, FramesPerSecond);
    Channel.WriteFloat(OffShortestFrameMs, ShortestFrameMs);
    Channel.WriteFloat(OffLongestFrameMs, LongestFrameMs);
    Channel.WriteInt64(OffPublishedUnixMs, static_cast<int64>((FDateTime::UtcNow() - FDateTime(1970, 1, 1)).GetTotalMilliseconds()));
}
