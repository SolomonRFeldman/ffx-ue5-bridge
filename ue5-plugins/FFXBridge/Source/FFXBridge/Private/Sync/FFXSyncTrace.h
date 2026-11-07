#pragma once

#include "CoreMinimal.h"

// Bot: Numbers match SyncTraceEvent in the mod's SyncTrace.cs.
enum class EFFXSyncTraceEvent : uint32
{
    UeWorldTickStart = 20,
    UeInputWrite     = 21,
    UeCameraDrive    = 22,
    UeEndFrame       = 23,
    UeRtEndFrame     = 24,
    UeClockRelease   = 25,
    UeClockPresented = 26,
    UeClockAwaited   = 27,
    UeClockAwaitBegin = 28,
    UeClockEarly      = 29,
    UeGateCapped      = 30,
};

// Bot: Proof of concept. QPC-stamped events in a ring shared with the mod's SyncTrace and an external probe, so
// stages in both processes read on one clock. The header also carries buttons the probe wants pressed.
namespace FFXSyncTrace
{
    void Open();
    void Mark(EFFXSyncTraceEvent Event, uint32 A = 0, uint32 B = 0, uint32 C = 0);
    uint32 ProbeButtonMask();
}
