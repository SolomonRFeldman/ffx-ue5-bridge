#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"
#include "HAL/Thread.h"
#include "Sync/FFXEarlyFrameChannel.h"
#include "Sync/FFXEditorBackgroundThrottle.h"

#include <atomic>

// Bot: Keeps FFX's time on UE5's clock: releases a tick when one is due at FFX's own rate through the gate FFX waits at
// (the mod's FrameGateModule) at the start of UE5's frame, at most one per frame and none until UE5 has taken the last, then waits a bounded time for the end of
// the released update, whose early record carries the camera and the frameId the mirror pixels will arrive under. Its
// heartbeat thread holds FFX at the gate for as long as it is open, through any hitch of UE5's game thread.
class FFXBRIDGE_API FFXFrameClock
{
public:
    static constexpr double AwaitCapSeconds = 0.012;

    ~FFXFrameClock();

    bool Open();
    void Close();

    bool TakeTickDue();
    void Release();

    // Bot: Tells FFX which of its frames UE5 may still read mirror pixels of; FFX reuses every other frame's textures.
    void HoldMirrorFrames(TConstArrayView<uint32> Frames);

    // Bot: True with Out filled once the newest released update's early record arrives: FFX then waits at the gate, so
    // its channels hold that update for the rest of UE5's frame. When the wait runs out, or FFX
    // skipped its update, nothing is selected, and after a wait that ran out later
    // frames check for it until the next release. A frame with nothing to select waits as long as the last one that had
    // something: frames that wait start their render later than ones that don't, so they would alternate long and short
    // and some would miss the refresh. Nothing waits while FFX isn't running.
    bool AwaitReleasedFrame(FFXEarlyFrameChannel& Frames, FFFXEarlyFrame& Out);

private:
    FFXSharedMemoryChannel Channel;
    FFXEditorBackgroundThrottle BackgroundThrottle;
    void* ReleaseEvent = nullptr;
    TUniquePtr<FThread> HeartbeatThread;
    std::atomic<bool> bHeartbeating = false;
    double NextTickSeconds = 0.0;
    double LastAwaitSeconds = 0.0;
    uint32 LatestReleased = 0;
    uint32 SelectedStep = 0;
    uint32 GivenUpRelease = 0;
    uint32 FfxSession = 0;
    bool bWarnedHeldOverflow = false;

    void Heartbeat();
    void StopHeartbeat();
    bool IsFfxAlive() const;
    bool HasUnselectedRelease() const;
    void FollowFfxRestart();
};
