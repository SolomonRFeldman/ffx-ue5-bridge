#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "FFXSharedMemoryChannel.h"

// Bot: Asks the running game to extract a level cluster to a payload file, over the
// FFX_UE5_LevelExtract MMF the mod's LevelExtractModule serves. One request in flight at a time;
// the mod answers within a game tick plus the extraction itself.
class FFXLevelExtractClient
{
public:
    enum class EResult : uint8 { Success, NoData, NotReady, Error, Timeout, Busy, ChannelClosed };

    using FOnComplete = TFunction<void(EResult)>;

    ~FFXLevelExtractClient() { CancelPoll(); }

    // Bot: Callback fires on the game thread. OutputPath must be absolute; the mod writes the file.
    void Request(const FString& ClusterPath, const FString& OutputPath, FOnComplete OnComplete);

    static const TCHAR* ResultToString(EResult Result);

private:
    static constexpr int32 ChannelSize    = 4096;
    static constexpr int32 OffRequestSeq  = 0;
    static constexpr int32 OffResponseSeq = 4;
    static constexpr int32 OffResponseCode = 8;
    static constexpr int32 OffClusterLen  = 12;
    static constexpr int32 OffOutputLen   = 14;
    static constexpr int32 OffText        = 16;

    void CancelPoll();

    FFXSharedMemoryChannel Channel;
    FTSTicker::FDelegateHandle PollHandle;
    uint32 PendingSeq = 0;
    double Deadline = 0.0;
    FOnComplete Pending;
};
