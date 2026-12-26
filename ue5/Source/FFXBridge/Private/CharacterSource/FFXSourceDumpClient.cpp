#include "CharacterSource/FFXSourceDumpClient.h"

#include "Channels/FFXEditorChannels.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSourceDumpClient)

#if WITH_EDITOR

namespace
{
    const TCHAR* const DumpChannelName             = TEXT("ffx.dump");
    constexpr double StallTimeoutSeconds           = 15.0;
    constexpr float  SourceDumpPollIntervalSeconds = 0.2f;
}

void FFXSourceDumpClient::Request(FOnProgress OnProgress, FOnComplete OnComplete)
{
    if (Complete)
    {
        OnComplete(EResult::Busy, FFFXDumpProgress());
        return;
    }

    Channels = FFFXEditorChannels::Share();
    // Bot: Random, as FFX still has its answer to the last editor's.
    PendingRequest = GetTypeHash(FGuid::NewGuid());
    bSent          = false;
    Last           = FFFXDumpProgress();
    Progress       = MoveTemp(OnProgress);
    Complete       = MoveTemp(OnComplete);
    StallDeadline  = FPlatformTime::Seconds() + StallTimeoutSeconds;

    PollHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this](float) { return Poll(); }), SourceDumpPollIntervalSeconds);
}

bool FFXSourceDumpClient::Poll()
{
    Channels->Refresh();
    if (!bSent) bSent = Channels->Send(DumpChannelName, FFFXDumpRequest{ PendingRequest });

    FFFXDumpProgress Current;
    const bool bAnswered = Channels->GetState(DumpChannelName, Current) && Current.Request == PendingRequest;
    const bool bMoved = bAnswered && (Last.Request != PendingRequest || Current.Done != Last.Done);
    if (bAnswered) Last = Current;

    if (bAnswered && Current.Stage != EFFXDumpStage::Running)
    {
        Finish(Current.Stage == EFFXDumpStage::Done ? EResult::Success
             : Current.Stage == EFFXDumpStage::NotReady ? EResult::NotReady : EResult::Error);
        return false;
    }
    if (bMoved)
    {
        StallDeadline = FPlatformTime::Seconds() + StallTimeoutSeconds;
        Progress(Current);
    }
    else if (FPlatformTime::Seconds() > StallDeadline)
    {
        Finish(EResult::Timeout);
        return false;
    }
    return true;
}

void FFXSourceDumpClient::Finish(EResult Result)
{
    FOnComplete Callback = MoveTemp(Complete);
    Complete = nullptr;
    Progress = nullptr;
    Channels.Reset();
    PollHandle.Reset();
    Callback(Result, Last);
}

void FFXSourceDumpClient::Stop()
{
    if (PollHandle.IsValid())
    {
        FTSTicker::GetCoreTicker().RemoveTicker(PollHandle);
        PollHandle.Reset();
    }
    Complete = nullptr;
    Progress = nullptr;
    Channels.Reset();
}

const TCHAR* FFXSourceDumpClient::ResultToString(EResult Result)
{
    switch (Result)
    {
        case EResult::Success:  return TEXT("Success");
        case EResult::NotReady: return TEXT("FFX hasn't loaded its models yet. Try again from the title screen or in game.");
        case EResult::Error:    return TEXT("FFX hit an error; see FfxUe5.DevDumpModule.log.");
        case EResult::Timeout:  return TEXT("FFX didn't answer. Is the game running with the mod?");
        case EResult::Busy:     return TEXT("A dump is already running.");
        default:                return TEXT("Unknown error.");
    }
}

#endif
