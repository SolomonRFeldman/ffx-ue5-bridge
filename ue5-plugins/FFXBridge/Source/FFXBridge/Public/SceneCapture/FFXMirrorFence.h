#pragma once

#include "CoreMinimal.h"

// Bot: The mod's shared completion fence: its completed value is the newest frameId whose mirror ring
// copies have finished on FFX's GPU. Read CPU-side each tick; never stalls. Zero until it opens.
class FFXBRIDGE_API FFXMirrorFence
{
public:
    ~FFXMirrorFence();

    uint64 CompletedValue();

private:
    bool EnsureOpen();

    void* Fence = nullptr;
    double NextRetrySeconds = 0.0;
    bool bReportedOpen = false;
};
