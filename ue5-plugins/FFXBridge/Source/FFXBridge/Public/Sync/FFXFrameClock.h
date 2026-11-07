#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"
#include "Sync/FFXEarlyFrameChannel.h"

// Bot: Proof of concept. Keeps FFX's time on UE5's clock: counts the ticks due at FFX's own rate and releases them
// through the gate FFX waits at (the mod's FrameGateModule) at the start of UE5's frame. Just before UE5 uses FFX's
// frame it waits a bounded time for the end of the released update, whose early record carries the camera and the
// frameId the mirror pixels will arrive under. Off until the probe sets the mode in the shared section.
class FFXBRIDGE_API FFXFrameClock
{
public:
    static constexpr double AwaitCapSeconds = 0.012;

    bool Open();
    void Close();

    void Heartbeat();
    bool IsEnabled() const;
    // Bot: Probe for a fully replaced scene: UE5's GPU stops waiting for FFX's mirror pixels, so the mirror may show
    // a stale slot.
    bool SkipsMirrorWait() const;

    int32 TakeTicksDue();
    void Release(int32 Ticks);

    // Bot: True with Out filled once the released update's early record arrives. A frame with no tick released waits
    // as long as the last one that had one: frames that wait start their render later than ones that don't, so they
    // would alternate long and short and some would miss the refresh.
    bool AwaitReleasedFrame(FFXEarlyFrameChannel& Frames, FFFXEarlyFrame& Out);

private:
    FFXSharedMemoryChannel Channel;
    void* ReleaseEvent = nullptr;
    double NextTickSeconds = 0.0;
    double LastAwaitSeconds = 0.0;
    uint32 PendingReleased = 0;
    bool bReleasePending = false;
    uint32 AppliedMaxFps = 0;
};
