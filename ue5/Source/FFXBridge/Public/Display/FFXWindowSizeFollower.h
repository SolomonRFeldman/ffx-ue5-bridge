#pragma once

#include "CoreMinimal.h"

// Bot: Keeps FFX's window at the size of UE5's view of FFX's frame. FFX resizes its swap chain to its window in its own
// frame and the mirror follows the swap chain, so FFX renders the pixels UE5 composes, whether UE5 launched FFX or found
// it running.
class FFXBRIDGE_API FFXWindowSizeFollower
{
public:
    // Bot: Game thread, every UE5 frame, paused or not.
    void Follow(uint32 FfxSession, FIntPoint ScreenSize);

private:
    // Bot: Each resize rebuilds FFX's swap chain and the mirror's textures, so a viewport being dragged is followed
    // once it holds still.
    static constexpr double SettleSeconds = 0.25;
    static constexpr double RetrySeconds = 1.0;

    // Bot: Once a size lands or another window is followed, the last request says nothing about the next.
    void ForgetRequest();

    void* Window = nullptr;
    uint32 WindowSession = 0;
    FIntPoint SettlingSize = FIntPoint::ZeroValue;
    double SettlingSince = 0.0;
    FIntPoint RequestedSize = FIntPoint::ZeroValue;
    double RequestedAt = 0.0;
    bool bWarnedForRequest = false;
};
