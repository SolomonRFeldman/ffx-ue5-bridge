#include "Effects/FFXSpellCastChannel.h"

namespace
{
    const TCHAR*     SectionName   = TEXT("FFX_UE5_Spells");
    constexpr uint32 LayoutVersion = 2;
    constexpr int32  ReadAttempts  = 4;

    constexpr int32 OffSequence       = 0;
    constexpr int32 OffLayout         = 4;
    constexpr int32 OffCount          = 8;
    constexpr int32 OffCasts          = 16;
    constexpr int32 MaxCasts          = 4;
    constexpr int32 MaxTargets        = 8;
    constexpr int32 OffCaster         = 16;
    constexpr int32 CastStride        = OffCaster + (1 + MaxTargets) * FFXBattleParticipantLayout::Stride;
    constexpr int32 SectionSize       = OffCasts + MaxCasts * CastStride;

    constexpr int32 CastPhase       = 0;
    constexpr int32 CastTargetCount = 1;
    constexpr int32 CastMagicId     = 4;
    constexpr int32 CastCounter     = 8;

    template <typename T>
    T ReadAt(const TArray<uint8>& Bytes, int32 Offset)
    {
        T Value;
        FMemory::Memcpy(&Value, Bytes.GetData() + Offset, sizeof(T));
        return Value;
    }

    bool IsPhase(uint8 Phase)
    {
        return Phase >= static_cast<uint8>(EFFXSpellPhase::Start) && Phase <= static_cast<uint8>(EFFXSpellPhase::Finish);
    }
}

bool FFXSpellCastChannel::TryRead(TArray<FFFXSpellCast>& Out)
{
    if (!Section.IsOpen() && !Section.Open(SectionName, SectionSize, false)) return false;

    Copy.SetNumUninitialized(SectionSize);
    for (int32 Attempt = 0; Attempt < ReadAttempts; ++Attempt)
    {
        const uint32 SequenceBefore = Section.ReadUInt32(OffSequence);
        if (SequenceBefore == 0) return false;
        if (SequenceBefore & 1u) continue;

        FPlatformMisc::MemoryBarrier();
        Section.ReadBytes(0, Copy.GetData(), SectionSize);
        FPlatformMisc::MemoryBarrier();

        if (Section.ReadUInt32(OffSequence) != SequenceBefore) continue;
        return Decode(Out);
    }
    return false;
}

bool FFXSpellCastChannel::Decode(TArray<FFFXSpellCast>& Out)
{
    const uint32 Layout = ReadAt<uint32>(Copy, OffLayout);
    if (Layout != LayoutVersion)
    {
        ReportLayout(FString::Printf(TEXT("layout %u, expected %u"), Layout, LayoutVersion));
        return false;
    }

    const uint32 Count = ReadAt<uint32>(Copy, OffCount);
    if (Count > MaxCasts)
    {
        ReportLayout(FString::Printf(TEXT("%u casts"), Count));
        return false;
    }

    Out.SetNum(Count);
    for (uint32 Index = 0; Index < Count; ++Index)
    {
        const int32 At          = OffCasts + static_cast<int32>(Index) * CastStride;
        const uint8 Phase       = ReadAt<uint8>(Copy, At + CastPhase);
        const uint8 TargetCount = ReadAt<uint8>(Copy, At + CastTargetCount);
        if (!IsPhase(Phase) || TargetCount > MaxTargets)
        {
            ReportLayout(FString::Printf(TEXT("phase %u with %u targets"), Phase, TargetCount));
            return false;
        }

        FFFXSpellCast& Cast = Out[Index];
        Cast.MagicId = ReadAt<int32>(Copy, At + CastMagicId);
        Cast.Phase   = static_cast<EFFXSpellPhase>(Phase);
        Cast.Counter = ReadAt<int32>(Copy, At + CastCounter);
        FFXBattleParticipantLayout::Read(Copy.GetData() + At + OffCaster, Cast.Caster);

        Cast.Targets.SetNum(TargetCount);
        for (int32 Target = 0; Target < TargetCount; ++Target)
        {
            FFXBattleParticipantLayout::Read(Copy.GetData() + At + OffCaster + (1 + Target) * FFXBattleParticipantLayout::Stride,
                                             Cast.Targets[Target]);
        }
    }
    return true;
}

void FFXSpellCastChannel::ReportLayout(const FString& Problem)
{
    if (bReportedLayout) return;
    bReportedLayout = true;
    UE_LOG(LogTemp, Error, TEXT("[spells] %s holds %s; rebuild the mod and the plugin together. No spell is spawned."),
           SectionName, *Problem);
}
