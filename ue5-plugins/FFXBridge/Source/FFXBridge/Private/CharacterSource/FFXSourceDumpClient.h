#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Containers/Ticker.h"
#include "FFXSharedMemoryChannel.h"

// Bot: Asks the running game for the whole-game dev dump over the FFX_UE5_DevDump MMF the mod's
// DevDumpChannel.cs serves, reporting its progress as it goes. One request in flight at a time; it times
// out when the game makes no progress for a while (e.g. it is not running).
class FFXSourceDumpClient
{
public:
    enum class EResult : uint8 { Success, NotReady, Error, Timeout, Busy, LayoutMismatch };

    struct FProgress
    {
        int32 Done   = 0;
        int32 Total  = 0;
        int32 Clips  = 0;
        int32 Errors = 0;
        int32 Skeletons = 0;
    };

    using FOnProgress = TFunction<void(const FProgress&)>;
    using FOnComplete = TFunction<void(EResult, const FProgress&)>;

    ~FFXSourceDumpClient() { Stop(); }

    // Bot: Callbacks fire on the game thread.
    void Request(FOnProgress OnProgress, FOnComplete OnComplete);

    static const TCHAR* ResultToString(EResult Result);

private:
    // Bot: The mod's DevDumpChannel.ResponseCode.
    enum class EResponseCode : uint32 { None = 0, Success = 1, NotReady = 3, Error = 4 };

    static constexpr uint32 LayoutVersion = 1;

    static constexpr int32 ChannelSize      = 64;
    static constexpr int32 OffLayoutVersion = 0;
    static constexpr int32 OffRequestSeq    = 4;
    static constexpr int32 OffResponseSeq   = 8;
    static constexpr int32 OffResponseCode  = 12;
    static constexpr int32 OffDone          = 16;
    static constexpr int32 OffTotal         = 20;
    static constexpr int32 OffClips         = 24;
    static constexpr int32 OffErrors        = 28;
    static constexpr int32 OffSkeletons     = 32;

    bool Poll();
    FProgress ReadProgress() const;
    void Finish(EResult Result);
    void Stop();

    FFXSharedMemoryChannel Channel;
    FTSTicker::FDelegateHandle PollHandle;
    uint32 PendingSeq = 0;
    int32  LastDone = -1;
    double StallDeadline = 0.0;
    FOnProgress Progress;
    FOnComplete Complete;
};

#endif
