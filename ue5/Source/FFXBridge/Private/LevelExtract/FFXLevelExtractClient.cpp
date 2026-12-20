#include "LevelExtract/FFXLevelExtractClient.h"

#include "Sync/FFXBootHold.h"

namespace
{
    constexpr double RequestTimeoutSeconds           = 60.0;
    constexpr float  LevelExtractPollIntervalSeconds = 0.1f;
}

void FFXLevelExtractClient::Request(const FString& ClusterPath, const FString& OutputPath, FOnComplete OnComplete)
{
    if (Pending)
    {
        OnComplete(EResult::Busy);
        return;
    }

    if (!Channel.IsOpen() && !Channel.Open(TEXT("FFX_UE5_LevelExtract"), ChannelSize, true))
    {
        OnComplete(EResult::ChannelClosed);
        return;
    }

    const FTCHARToUTF8 ClusterUtf8(*ClusterPath);
    const FTCHARToUTF8 OutputUtf8(*OutputPath);

    if (OffText + ClusterUtf8.Length() + OutputUtf8.Length() > ChannelSize)
    {
        OnComplete(EResult::Error);
        return;
    }

    Channel.WriteBytes(OffText, reinterpret_cast<const uint8*>(ClusterUtf8.Get()), ClusterUtf8.Length());
    Channel.WriteBytes(OffText + ClusterUtf8.Length(),
                       reinterpret_cast<const uint8*>(OutputUtf8.Get()), OutputUtf8.Length());
    Channel.WriteUInt16(OffClusterLen, static_cast<uint16>(ClusterUtf8.Length()));
    Channel.WriteUInt16(OffOutputLen, static_cast<uint16>(OutputUtf8.Length()));

    PendingSeq = Channel.ReadUInt32(OffRequestSeq) + 1;
    Channel.WriteUInt32(OffRequestSeq, PendingSeq);

    Pending  = MoveTemp(OnComplete);
    Deadline = FPlatformTime::Seconds() + RequestTimeoutSeconds;

    PollHandle = FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateLambda([this](float)
        {
            // Bot: FFX may still be booting towards its hold, so the release repeats until it answers.
            FFXBootHold::Release();
            if (Channel.ReadUInt32(OffResponseSeq) == PendingSeq)
            {
                const uint32 Code = Channel.ReadUInt32(OffResponseCode);
                EResult Result;
                switch (Code)
                {
                    case 1:  Result = EResult::Success;  break;
                    case 2:  Result = EResult::NoData;   break;
                    case 3:  Result = EResult::NotReady; break;
                    default: Result = EResult::Error;    break;
                }

                FOnComplete Callback = MoveTemp(Pending);
                Pending = nullptr;
                PollHandle.Reset();
                Callback(Result);
                return false;
            }

            if (FPlatformTime::Seconds() > Deadline)
            {
                FOnComplete Callback = MoveTemp(Pending);
                Pending = nullptr;
                PollHandle.Reset();
                Callback(EResult::Timeout);
                return false;
            }

            return true;
        }),
        LevelExtractPollIntervalSeconds);
}

void FFXLevelExtractClient::CancelPoll()
{
    if (PollHandle.IsValid())
    {
        FTSTicker::GetCoreTicker().RemoveTicker(PollHandle);
        PollHandle.Reset();
    }
    Pending = nullptr;
}

const TCHAR* FFXLevelExtractClient::ResultToString(EResult Result)
{
    switch (Result)
    {
        case EResult::Success:       return TEXT("Success");
        case EResult::NoData:        return TEXT("NoData (cluster loaded but held no usable meshes)");
        case EResult::NotReady:      return TEXT("NotReady (game device or loader not up yet)");
        case EResult::Error:         return TEXT("Error (see FfxUe5.LevelExtractModule.log)");
        case EResult::Timeout:       return TEXT("Timeout (is the game running?)");
        case EResult::Busy:          return TEXT("Busy (a request is already in flight)");
        case EResult::ChannelClosed: return TEXT("ChannelClosed (could not open the shared section)");
        default:                     return TEXT("Unknown");
    }
}
