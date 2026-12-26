#include "LevelExtract/FFXLevelExtractClient.h"

#include "Channels/FFXEditorChannels.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXLevelExtractClient)

#if WITH_EDITOR

namespace
{
    const TCHAR* const LevelExtractChannelName       = TEXT("ffx.level-extract");
    constexpr double RequestTimeoutSeconds           = 60.0;
    constexpr float  LevelExtractPollIntervalSeconds = 0.1f;

    FFXLevelExtractClient::EResult LevelExtractResultOf(EFFXLevelExtractOutcome Outcome)
    {
        switch (Outcome)
        {
            case EFFXLevelExtractOutcome::Success:  return FFXLevelExtractClient::EResult::Success;
            case EFFXLevelExtractOutcome::NoData:   return FFXLevelExtractClient::EResult::NoData;
            case EFFXLevelExtractOutcome::NotReady: return FFXLevelExtractClient::EResult::NotReady;
            default:                                return FFXLevelExtractClient::EResult::Error;
        }
    }
}

void FFXLevelExtractClient::Request(const FString& ClusterPath, const FString& OutputPath, FOnComplete OnComplete)
{
    if (Pending)
    {
        OnComplete(EResult::Busy);
        return;
    }

    Channels = FFFXEditorChannels::Share();
    // Bot: Random, as FFX still has its answer to the last editor's.
    PendingRequest.Request     = GetTypeHash(FGuid::NewGuid());
    PendingRequest.ClusterPath = ClusterPath;
    PendingRequest.OutputPath  = OutputPath;
    bSent    = false;
    Pending  = MoveTemp(OnComplete);
    Deadline = FPlatformTime::Seconds() + RequestTimeoutSeconds;

    PollHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this](float) { return Poll(); }), LevelExtractPollIntervalSeconds);
}

bool FFXLevelExtractClient::Poll()
{
    Channels->Refresh();
    if (!bSent) bSent = Channels->Send(LevelExtractChannelName, PendingRequest);

    FFFXLevelExtractAnswer Answer;
    if (Channels->GetState(LevelExtractChannelName, Answer) && Answer.Request == PendingRequest.Request)
    {
        Finish(LevelExtractResultOf(Answer.Outcome));
        return false;
    }
    if (FPlatformTime::Seconds() > Deadline)
    {
        Finish(EResult::Timeout);
        return false;
    }
    return true;
}

void FFXLevelExtractClient::Finish(EResult Result)
{
    FOnComplete Callback = MoveTemp(Pending);
    Pending = nullptr;
    Channels.Reset();
    PollHandle.Reset();
    Callback(Result);
}

void FFXLevelExtractClient::CancelPoll()
{
    if (PollHandle.IsValid())
    {
        FTSTicker::GetCoreTicker().RemoveTicker(PollHandle);
        PollHandle.Reset();
    }
    Pending = nullptr;
    Channels.Reset();
}

const TCHAR* FFXLevelExtractClient::ResultToString(EResult Result)
{
    switch (Result)
    {
        case EResult::Success:  return TEXT("Success");
        case EResult::NoData:   return TEXT("NoData (cluster loaded but held no usable meshes)");
        case EResult::NotReady: return TEXT("NotReady (game device or loader not up yet)");
        case EResult::Error:    return TEXT("Error (see FfxUe5.LevelExtractModule.log)");
        case EResult::Timeout:  return TEXT("Timeout (is the game running?)");
        case EResult::Busy:     return TEXT("Busy (a request is already in flight)");
        default:                return TEXT("Unknown");
    }
}

#endif
