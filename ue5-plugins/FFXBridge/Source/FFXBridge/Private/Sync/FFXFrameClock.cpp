#include "Sync/FFXFrameClock.h"

#include "HAL/IConsoleManager.h"
#include "Sync/FFXSyncTrace.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace
{
    // Bot: Layout matches FrameGateChannel in the mod.
    constexpr int32 SectionSize         = 64;
    constexpr int32 OffMode             = 0;
    constexpr int32 OffReleased         = 4;
    constexpr int32 OffCadence          = 12;
    constexpr int32 OffHeartbeat        = 16;
    constexpr int32 OffMaxFps           = 28;

    constexpr uint32 ModeClock          = 1u << 1;
    constexpr uint32 ModeSkipMirrorWait = 1u << 3;

    constexpr double SecondsPerCadenceUnit = 1.0 / 59.94005994005994;
    constexpr int32  MaxTicksPerFrame      = 3;
}

bool FFXFrameClock::Open()
{
    ReleaseEvent = CreateEventW(nullptr, false, false, TEXT("FFX_UE5_FrameGate_Release"));
    return Channel.Open(TEXT("FFX_UE5_FrameGate"), SectionSize, true) && ReleaseEvent;
}

void FFXFrameClock::Close()
{
    Channel.Close();
    if (ReleaseEvent)
    {
        CloseHandle(ReleaseEvent);
        ReleaseEvent = nullptr;
    }
}

void FFXFrameClock::Heartbeat()
{
    Channel.WriteUInt32(OffHeartbeat, ::GetTickCount());

    const uint32 MaxFps = Channel.ReadUInt32(OffMaxFps);
    if (MaxFps != 0 && MaxFps != AppliedMaxFps)
    {
        AppliedMaxFps = MaxFps;
        IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))->Set(static_cast<float>(MaxFps), ECVF_SetByCode);
    }
}

bool FFXFrameClock::IsEnabled() const
{
    return (Channel.ReadUInt32(OffMode) & ModeClock) != 0;
}

bool FFXFrameClock::SkipsMirrorWait() const
{
    return (Channel.ReadUInt32(OffMode) & ModeSkipMirrorWait) != 0;
}

int32 FFXFrameClock::TakeTicksDue()
{
    const uint32 Cadence = Channel.ReadUInt32(OffCadence);
    if (Cadence == 0) return 0;

    const double Period = Cadence * SecondsPerCadenceUnit;
    const double Now    = FPlatformTime::Seconds();
    if (NextTickSeconds == 0.0) NextTickSeconds = Now;

    int32 Due = 0;
    while (Now >= NextTickSeconds && Due < MaxTicksPerFrame)
    {
        ++Due;
        NextTickSeconds += Period;
    }
    if (Now >= NextTickSeconds) NextTickSeconds = Now + Period;
    return Due;
}

void FFXFrameClock::Release(int32 Ticks)
{
    const uint32 Released = Channel.ReadUInt32(OffReleased) + Ticks;
    Channel.WriteUInt32(OffReleased, Released);
    SetEvent(ReleaseEvent);
    FFXSyncTrace::Mark(EFFXSyncTraceEvent::UeClockRelease, Released, Ticks);

    PendingReleased = Released;
    bReleasePending = true;
}

bool FFXFrameClock::AwaitReleasedFrame(FFXEarlyFrameChannel& Frames, FFFXEarlyFrame& Out)
{
    if (!bReleasePending)
    {
        const double End = FPlatformTime::Seconds() + LastAwaitSeconds;
        while (FPlatformTime::Seconds() < End)
        {
            FPlatformProcess::YieldThread();
        }
        return false;
    }
    bReleasePending = false;
    const uint32 Released = PendingReleased;
    FFXSyncTrace::Mark(EFFXSyncTraceEvent::UeClockAwaitBegin, Released);

    const double Start    = FPlatformTime::Seconds();
    const double Deadline = Start + AwaitCapSeconds;

    bool bArrived = false;
    while (FPlatformTime::Seconds() < Deadline)
    {
        if (Frames.TryRead(Out) && static_cast<int32>(Out.Step - Released) >= 0)
        {
            bArrived = true;
            break;
        }
        FPlatformProcess::YieldThread();
    }
    LastAwaitSeconds = FPlatformTime::Seconds() - Start;

    if (bArrived)
    {
        FFXSyncTrace::Mark(EFFXSyncTraceEvent::UeClockEarly, Out.Step, Out.FrameId, Out.bFromGameState ? 1u : 0u);
    }
    else
    {
        FFXSyncTrace::Mark(EFFXSyncTraceEvent::UeClockAwaited, Released);
    }
    return bArrived;
}
