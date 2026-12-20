#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: ffx-game-harness -> plugin request to start or stop a trace, mirrored by ffx-game-harness's
// GameHarnessTraceClient. The harness writes the output path (empty = stop) then bumps RequestSeq; the plugin
// answers with AckResult, then AckSeq = RequestSeq.
class FFXGameHarnessTraceChannel
{
public:
    // Bot: Set in the environment of every editor the harness launches; mirrors GameHarnessLayout.LaunchFlag.
    static constexpr const TCHAR* LaunchFlag = TEXT("FFX_UE5_GAMEHARNESS");
    static constexpr const TCHAR* Name = TEXT("FFX_UE5_GameHarnessTrace");
    static constexpr int32 Size = 1024;

    bool Open() { return Channel.IsOpen() || Channel.Open(Name, Size, true); }

    // Bot: True once per new request, with the path to trace to, or empty to stop.
    bool TryTakeRequest(FString& OutPath);
    void Acknowledge(bool bSucceeded);

private:
    static constexpr int32 OffRequestSeq = 0;
    static constexpr int32 OffAckSeq     = 4;
    static constexpr int32 OffAckResult  = 8; // Bot: 1 when the request was carried out, 0 when the file wouldn't open
    static constexpr int32 OffPathLength = 12;
    static constexpr int32 OffPath       = 16;

    FFXSharedMemoryChannel Channel;
    uint32 HandledSeq = 0;
    bool bPrimed = false;
};
