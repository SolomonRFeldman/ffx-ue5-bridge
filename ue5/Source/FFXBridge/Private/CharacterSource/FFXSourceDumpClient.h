#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "FFXSourceDumpClient.generated.h"

class FFFXEditorChannels;

// Bot: The message ffx.dump to the mod's DevDumpModule.cs: dump the whole game. Request is its number.
USTRUCT()
struct FFFXDumpRequest
{
    GENERATED_BODY()

    UPROPERTY() uint32 Request = 0;
};

UENUM()
enum class EFFXDumpStage : uint8 { Running, Done, NotReady, Failed };

// Bot: The channel ffx.dump from that module: how the dump last asked for is getting on.
USTRUCT()
struct FFFXDumpProgress
{
    GENERATED_BODY()

    UPROPERTY() uint32 Request = 0;
    UPROPERTY() EFFXDumpStage Stage = EFFXDumpStage::Running;
    UPROPERTY() int32 Done = 0;
    UPROPERTY() int32 Total = 0;
    UPROPERTY() int32 Clips = 0;
    UPROPERTY() int32 Errors = 0;
    UPROPERTY() int32 Skeletons = 0;
};

#if WITH_EDITOR

// Bot: Asks the running game for the whole-game dev dump, reporting its progress as it goes. One request in flight at a
// time; it times out when the game makes no progress for a while (e.g. it is not running).
class FFXSourceDumpClient
{
public:
    enum class EResult : uint8 { Success, NotReady, Error, Timeout, Busy };

    using FOnProgress = TFunction<void(const FFFXDumpProgress&)>;
    using FOnComplete = TFunction<void(EResult, const FFFXDumpProgress&)>;

    ~FFXSourceDumpClient() { Stop(); }

    // Bot: Callbacks fire on the game thread.
    void Request(FOnProgress OnProgress, FOnComplete OnComplete);

    static const TCHAR* ResultToString(EResult Result);

private:
    bool Poll();
    void Finish(EResult Result);
    void Stop();

    TSharedPtr<FFFXEditorChannels> Channels;
    FTSTicker::FDelegateHandle PollHandle;
    uint32 PendingRequest = 0;
    bool bSent = false;
    FFFXDumpProgress Last;
    double StallDeadline = 0.0;
    FOnProgress Progress;
    FOnComplete Complete;
};

#endif
