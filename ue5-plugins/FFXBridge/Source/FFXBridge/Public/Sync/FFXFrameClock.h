#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"
#include "Sync/FFXEarlyFrameChannel.h"
#include "Sync/FFXEditorBackgroundThrottle.h"

// Bot: Keeps FFX's time on UE5's clock: releases a tick when one is due at FFX's own rate through the gate FFX waits at
// (the mod's FrameGateModule) at the start of UE5's frame, at most one per frame. Just before UE5 uses FFX's frame it waits a
// bounded time for the end of the released update, whose early record carries the camera and the frameId the mirror
// pixels will arrive under.
class FFXBRIDGE_API FFXFrameClock
{
public:
    static constexpr double AwaitCapSeconds = 0.012;

    bool Open();
    void Close();

    void Heartbeat();

    bool TakeTickDue();
    void Release();

    // Bot: True with Out filled once the newest released update's early record arrives, or, when the wait runs out,
    // with the newest record not yet selected; until the newest release is selected later frames check for it. A
    // frame with nothing to select waits as long as the last one that had something: frames that wait start their
    // render later than ones that don't, so they would alternate long and short and some would miss the refresh.
    // Nothing waits while FFX isn't running.
    bool AwaitReleasedFrame(FFXEarlyFrameChannel& Frames, FFFXEarlyFrame& Out);

private:
    FFXSharedMemoryChannel Channel;
    FFXEditorBackgroundThrottle BackgroundThrottle;
    void* ReleaseEvent = nullptr;
    double NextTickSeconds = 0.0;
    double LastAwaitSeconds = 0.0;
    uint32 LatestReleased = 0;
    uint32 SelectedStep = 0;
    uint32 GivenUpRelease = 0;

    bool IsFfxAlive() const;
    bool HasUnselectedRelease() const;
};
