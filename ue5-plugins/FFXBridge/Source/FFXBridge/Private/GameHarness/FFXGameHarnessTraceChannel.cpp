#include "GameHarness/FFXGameHarnessTraceChannel.h"

bool FFXGameHarnessTraceChannel::TryTakeRequest(FString& OutPath)
{
    if (!Channel.IsOpen()) return false;

    const uint32 Seq = Channel.ReadUInt32(OffRequestSeq);

    // Bot: The harness keeps the section alive across play sessions, so a request already in it is an old one.
    if (!bPrimed)
    {
        bPrimed = true;
        HandledSeq = Seq;
        return false;
    }
    if (Seq == HandledSeq) return false;
    HandledSeq = Seq;

    const int32 Length = FMath::Min<int32>(Channel.ReadUInt16(OffPathLength), Size - OffPath);
    TArray<uint8> Utf8;
    Utf8.SetNumUninitialized(Length);
    Channel.ReadBytes(OffPath, Utf8.GetData(), Length);

    OutPath = FString(FUTF8ToTCHAR(reinterpret_cast<const ANSICHAR*>(Utf8.GetData()), Length));
    return true;
}

void FFXGameHarnessTraceChannel::Acknowledge(bool bSucceeded)
{
    Channel.WriteUInt32(OffAckResult, bSucceeded ? 1 : 0);
    FPlatformMisc::MemoryBarrier();
    Channel.WriteUInt32(OffAckSeq, HandledSeq);
}
