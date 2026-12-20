#include "Compositor/FFXFrameWait.h"

#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"

namespace
{
    constexpr double WaitCapSeconds = 0.05;
}

bool FFXFrameWait::Take(uint32 FrameId, TFunctionRef<EFFXFrameTake()> TryTake)
{
    if (FrameId == GaveUpOnFrameId) return TryTake() == EFFXFrameTake::Taken;

    const double GiveUpAt = FPlatformTime::Seconds() + WaitCapSeconds;
    for (EFFXFrameTake Take = TryTake(); Take != EFFXFrameTake::Taken; Take = TryTake())
    {
        if (Take == EFFXFrameTake::Lost)
        {
            GaveUpOnFrameId = FrameId;
            return false;
        }
        if (FPlatformTime::Seconds() >= GiveUpAt)
        {
            if (++Missed % 30 == 1)
            {
                UE_LOG(LogTemp, Warning, TEXT("FFXBridge: frame %u's layers or effects didn't arrive within %.0f ms; the last frame's show (%d so far)"),
                    FrameId, WaitCapSeconds * 1000.0, Missed);
            }
            GaveUpOnFrameId = FrameId;
            return false;
        }
        FPlatformProcess::YieldThread();
    }
    return true;
}
