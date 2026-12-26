#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "FFXLevelExtractClient.generated.h"

class FFFXEditorChannels;

// Bot: The message ffx.level-extract to the mod's LevelExtractModule.cs: write a level cluster's geometry to a file.
// Request is its number.
USTRUCT()
struct FFFXLevelExtractRequest
{
    GENERATED_BODY()

    UPROPERTY() uint32 Request = 0;
    UPROPERTY() FString ClusterPath;
    UPROPERTY() FString OutputPath;
};

UENUM()
enum class EFFXLevelExtractOutcome : uint8 { Success, NoData, NotReady, Error };

// Bot: The channel ffx.level-extract from that module: how the last request ended.
USTRUCT()
struct FFFXLevelExtractAnswer
{
    GENERATED_BODY()

    UPROPERTY() uint32 Request = 0;
    UPROPERTY() EFFXLevelExtractOutcome Outcome = EFFXLevelExtractOutcome::Error;
};

#if WITH_EDITOR

// Bot: Asks the running game to extract a level cluster to a payload file. One request in flight at a time; the mod
// answers within a game tick plus the extraction itself.
class FFXLevelExtractClient
{
public:
    enum class EResult : uint8 { Success, NoData, NotReady, Error, Timeout, Busy };

    using FOnComplete = TFunction<void(EResult)>;

    ~FFXLevelExtractClient() { CancelPoll(); }

    // Bot: Callback fires on the game thread. OutputPath must be absolute; the mod writes the file.
    void Request(const FString& ClusterPath, const FString& OutputPath, FOnComplete OnComplete);

    static const TCHAR* ResultToString(EResult Result);

private:
    bool Poll();
    void Finish(EResult Result);
    void CancelPoll();

    TSharedPtr<FFFXEditorChannels> Channels;
    FTSTicker::FDelegateHandle PollHandle;
    FFFXLevelExtractRequest PendingRequest;
    bool bSent = false;
    double Deadline = 0.0;
    FOnComplete Pending;
};

#endif
