#include "CharacterSource/FFXSourceDumpClient.h"

#include "Sync/FFXBootHold.h"

#if WITH_EDITOR

namespace
{
    constexpr double StallTimeoutSeconds           = 15.0;
    constexpr float  SourceDumpPollIntervalSeconds = 0.2f;
}

void FFXSourceDumpClient::Request(FOnProgress OnProgress, FOnComplete OnComplete)
{
    if (Complete)
    {
        OnComplete(EResult::Busy, FProgress());
        return;
    }

    if (!Channel.IsOpen()) Channel.Open(TEXT("FFX_UE5_DevDump"), ChannelSize, true);

    // Bot: 0 until the mod opens the channel; a game that never does times out below.
    const uint32 Layout = Channel.ReadUInt32(OffLayoutVersion);
    if (Layout != 0 && Layout != LayoutVersion)
    {
        UE_LOG(LogTemp, Error, TEXT("[dev-dump] FFX_UE5_DevDump layout %u, expected %u"), Layout, LayoutVersion);
        OnComplete(EResult::LayoutMismatch, FProgress());
        return;
    }

    // Bot: The last dump's counts stay in the section until the mod's first progress write.
    for (int32 Offset = OffDone; Offset <= OffSkeletons; Offset += sizeof(uint32)) Channel.WriteUInt32(Offset, 0);

    PendingSeq = Channel.ReadUInt32(OffRequestSeq) + 1;
    Channel.WriteUInt32(OffRequestSeq, PendingSeq);

    Progress      = MoveTemp(OnProgress);
    Complete      = MoveTemp(OnComplete);
    LastDone      = -1;
    StallDeadline = FPlatformTime::Seconds() + StallTimeoutSeconds;

    PollHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this](float) { return Poll(); }), SourceDumpPollIntervalSeconds);
}

bool FFXSourceDumpClient::Poll()
{
    // Bot: FFX may still be booting towards its hold, so the release repeats until it answers.
    FFXBootHold::Release();
    if (Channel.ReadUInt32(OffResponseSeq) == PendingSeq)
    {
        switch (static_cast<EResponseCode>(Channel.ReadUInt32(OffResponseCode)))
        {
            case EResponseCode::Success:  Finish(EResult::Success);  break;
            case EResponseCode::NotReady: Finish(EResult::NotReady); break;
            default:                      Finish(EResult::Error);    break;
        }
        return false;
    }

    const FProgress Current = ReadProgress();
    if (Current.Done != LastDone)
    {
        LastDone      = Current.Done;
        StallDeadline = FPlatformTime::Seconds() + StallTimeoutSeconds;
        if (Current.Total > 0) Progress(Current);
    }
    else if (FPlatformTime::Seconds() > StallDeadline)
    {
        Finish(EResult::Timeout);
        return false;
    }

    return true;
}

FFXSourceDumpClient::FProgress FFXSourceDumpClient::ReadProgress() const
{
    FProgress Current;
    Current.Done   = int32(Channel.ReadUInt32(OffDone));
    Current.Total  = int32(Channel.ReadUInt32(OffTotal));
    Current.Clips  = int32(Channel.ReadUInt32(OffClips));
    Current.Errors = int32(Channel.ReadUInt32(OffErrors));
    Current.Skeletons = int32(Channel.ReadUInt32(OffSkeletons));
    return Current;
}

void FFXSourceDumpClient::Finish(EResult Result)
{
    const FProgress Final = ReadProgress();
    FOnComplete Callback = MoveTemp(Complete);
    Complete = nullptr;
    Progress = nullptr;
    PollHandle.Reset();
    Callback(Result, Final);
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
}

const TCHAR* FFXSourceDumpClient::ResultToString(EResult Result)
{
    switch (Result)
    {
        case EResult::Success:        return TEXT("Success");
        case EResult::NotReady:       return TEXT("FFX hasn't loaded its models yet. Try again from the title screen or in game.");
        case EResult::Error:          return TEXT("FFX hit an error; see FfxUe5.DevDumpModule.log.");
        case EResult::Timeout:        return TEXT("FFX didn't answer. Is the game running with the mod?");
        case EResult::Busy:           return TEXT("A dump is already running.");
        case EResult::LayoutMismatch: return TEXT("The mod and the plugin disagree on the dump channel. Rebuild whichever is older.");
        default:                      return TEXT("Unknown error.");
    }
}

#endif
