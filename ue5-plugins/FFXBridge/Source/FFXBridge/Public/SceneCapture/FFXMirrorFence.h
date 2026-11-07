#pragma once

#include "CoreMinimal.h"
#include "Templates/UniquePtr.h"

class FFXMirrorGate;

// Bot: The mod's shared completion fence: its completed value is the newest frameId whose mirror ring
// copies have finished on FFX's GPU. Read CPU-side each tick; never stalls. Zero until it opens.
class FFXBRIDGE_API FFXMirrorFence
{
public:
    FFXMirrorFence();
    ~FFXMirrorFence();

    uint64 CompletedValue();

    // Bot: Makes UE5's graphics queue wait, at most CapSeconds, for FFX to finish mirror frame Value before this
    // frame's rendering, so the game thread doesn't.
    void WaitOnGpu(uint64 Value, double CapSeconds);

private:
    bool EnsureOpen();

    void* Fence = nullptr;
    double NextRetrySeconds = 0.0;
    bool bReportedOpen = false;
    TUniquePtr<FFXMirrorGate> Gate;
};
