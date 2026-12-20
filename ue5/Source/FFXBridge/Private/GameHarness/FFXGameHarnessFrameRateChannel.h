#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: Plugin -> ffx-game-harness: the play session's frame rate and the shortest and longest frame time, and when the
// player last gave UE5 input (any device, as Slate saw it), mirrored by ffx-game-harness's Ue5FrameRateReader. Rewritten
// about once a second; PublishedUnixMs says how fresh it is. The section exists only while a play session runs.
class FFXGameHarnessFrameRateChannel
{
public:
    static constexpr const TCHAR* Name = TEXT("FFX_UE5_GameHarnessFrameRate");
    static constexpr int32  Size          = 64;
    static constexpr uint32 LayoutVersion = 1;

    bool Open();
    void Close() { Channel.Close(); }
    void Publish(float FramesPerSecond, float ShortestFrameMs, float LongestFrameMs, TOptional<double> SecondsSinceUserInput);

private:
    static constexpr int32 OffLayoutVersion   = 0;
    static constexpr int32 OffFramesPerSecond = 4;  // Bot: f32s over the last second or more
    static constexpr int32 OffPublishedUnixMs = 8;  // Bot: i64, UTC
    static constexpr int32 OffShortestFrameMs = 16;
    static constexpr int32 OffLongestFrameMs  = 20;
    static constexpr int32 OffUserInputUnixMs = 24; // Bot: i64, UTC; 0 before any input

    FFXSharedMemoryChannel Channel;
};
