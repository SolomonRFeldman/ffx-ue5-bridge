#include "Sync/FFXFrameClock.h"

#include "Sync/FFXFrameGateLayout.h"

#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace
{
    constexpr float  HeartbeatIntervalSeconds = 0.05f;
    constexpr double SecondsPerCadenceUnit    = 1.0 / 59.94005994005994;
}

bool FFXFrameClock::Open()
{
    BackgroundThrottle.Suspend();
    ReleaseEvent = CreateEventW(nullptr, false, false, FFXFrameGateLayout::ReleaseEventName);
    if (!Channel.Open(FFXFrameGateLayout::SectionName, FFXFrameGateLayout::SectionSize, true) || !ReleaseEvent) return false;
    HoldMirrorFrames({});

    bHeartbeating = true;
    HeartbeatThread = MakeUnique<FThread>(TEXT("FFXFrameGateHeartbeat"), [this]()
    {
        while (bHeartbeating)
        {
            Heartbeat();
            FPlatformProcess::Sleep(HeartbeatIntervalSeconds);
        }
    });
    return true;
}

FFXFrameClock::~FFXFrameClock()
{
    StopHeartbeat();
}

void FFXFrameClock::StopHeartbeat()
{
    bHeartbeating = false;
    if (!HeartbeatThread) return;

    HeartbeatThread->Join();
    HeartbeatThread.Reset();
}

void FFXFrameClock::Close()
{
    StopHeartbeat();
    BackgroundThrottle.Restore();
    Channel.Close();
    if (ReleaseEvent)
    {
        CloseHandle(ReleaseEvent);
        ReleaseEvent = nullptr;
    }
}

void FFXFrameClock::Heartbeat()
{
    Channel.WriteUInt32(FFXFrameGateLayout::OffUeHeartbeat, ::GetTickCount());
}

bool FFXFrameClock::IsFfxAlive() const
{
    return ::GetTickCount() - Channel.ReadUInt32(FFXFrameGateLayout::OffFfxHeartbeat) < FFXFrameGateLayout::HeartbeatStaleMilliseconds;
}

bool FFXFrameClock::TakeTickDue()
{
    FollowFfxRestart();

    // Bot: While FFX is stalled mid-step or gone the clock stops, and nothing is released while FFX still has a tick
    // it hasn't started, or one UE5 hasn't taken, so UE5 sees every update: below its own rate FFX slows with UE5, as it
    // slows by itself when it can't hold its rate.
    const uint32 Cadence = Channel.ReadUInt32(FFXFrameGateLayout::OffCadence);
    if (Cadence == 0 || !IsFfxAlive())
    {
        NextTickSeconds = 0.0;
        return false;
    }
    if (Channel.ReadUInt32(FFXFrameGateLayout::OffConsumed) != Channel.ReadUInt32(FFXFrameGateLayout::OffReleased)) return false;
    if (HasUnselectedRelease()) return false;

    const double Period = Cadence * SecondsPerCadenceUnit;
    const double Now    = FPlatformTime::Seconds();
    if (NextTickSeconds == 0.0) NextTickSeconds = Now;
    if (Now < NextTickSeconds) return false;

    NextTickSeconds += Period;
    if (Now >= NextTickSeconds) NextTickSeconds = Now + Period;
    return true;
}

void FFXFrameClock::FollowFfxRestart()
{
    const uint32 Session = Channel.ReadUInt32(FFXFrameGateLayout::OffFfxSession);
    if (Session == FfxSession) return;

    // Bot: A tick the last FFX started and never finished.
    FfxSession = Session;
    SelectedStep = Channel.ReadUInt32(FFXFrameGateLayout::OffConsumed);
}

void FFXFrameClock::Release()
{
    const uint32 Released = Channel.ReadUInt32(FFXFrameGateLayout::OffReleased) + 1;
    Channel.WriteUInt32(FFXFrameGateLayout::OffReleased, Released);
    SetEvent(ReleaseEvent);

    LatestReleased = Released;
}

void FFXFrameClock::HoldMirrorFrames(TConstArrayView<uint32> Frames)
{
    if (Frames.Num() > FFXFrameGateLayout::HeldMirrorFrameCapacity && !bWarnedHeldOverflow)
    {
        bWarnedHeldOverflow = true;
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: UE5 holds %d FFX mirror frames, more than the %d FFX can be told of; FFX may draw over frames UE5 still reads"),
            Frames.Num(), FFXFrameGateLayout::HeldMirrorFrameCapacity);
    }
    const int32 Count = FMath::Min(Frames.Num(), FFXFrameGateLayout::HeldMirrorFrameCapacity);

    // Bot: A seqlock: odd while writing, so the mod rereads a list it caught mid-write.
    const uint32 Writing = Channel.ReadUInt32(FFXFrameGateLayout::OffHeldMirrorVersion) | 1;
    Channel.WriteUInt32(FFXFrameGateLayout::OffHeldMirrorVersion, Writing);
    FPlatformMisc::MemoryBarrier();
    Channel.WriteUInt32(FFXFrameGateLayout::OffHeldMirrorCount, Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Channel.WriteUInt32(FFXFrameGateLayout::OffHeldMirrorFrames + Index * sizeof(uint32), Frames[Index]);
    }
    FPlatformMisc::MemoryBarrier();
    Channel.WriteUInt32(FFXFrameGateLayout::OffHeldMirrorVersion, Writing + 1);
}

bool FFXFrameClock::HasUnselectedRelease() const
{
    return static_cast<int32>(LatestReleased - SelectedStep) > 0;
}

bool FFXFrameClock::AwaitReleasedFrame(FFXEarlyFrameChannel& Frames, FFFXEarlyFrame& Out)
{
    if (!IsFfxAlive())
    {
        LastAwaitSeconds = 0.0;
        return false;
    }
    if (!HasUnselectedRelease())
    {
        const double End = FPlatformTime::Seconds() + LastAwaitSeconds;
        while (FPlatformTime::Seconds() < End)
        {
            FPlatformProcess::YieldThread();
        }
        return false;
    }
    // Bot: A release that already ran out one full wait (FFX is mid-load or stalling) is only checked for after that,
    // so UE5 keeps its frame rate until FFX answers or goes stale.
    const double Start    = FPlatformTime::Seconds();
    const double Deadline = LatestReleased == GivenUpRelease ? Start : Start + AwaitCapSeconds;

    do
    {
        if (Frames.TryRead(Out) && static_cast<int32>(Out.Step - LatestReleased) >= 0)
        {
            SelectedStep = Out.Step;
            LastAwaitSeconds = FPlatformTime::Seconds() - Start;
            return !Out.bSkipped;
        }
        FPlatformProcess::YieldThread();
    } while (FPlatformTime::Seconds() < Deadline);

    GivenUpRelease = LatestReleased;
    LastAwaitSeconds = 0.0;
    return false;
}
