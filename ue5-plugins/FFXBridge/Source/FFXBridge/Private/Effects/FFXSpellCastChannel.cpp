#include "Effects/FFXSpellCastChannel.h"

namespace
{
    const TCHAR*     SectionName   = TEXT("FFX_UE5_Spells");
    constexpr uint32 LayoutVersion = 3;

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

    bool IsPhase(uint8 Phase)
    {
        return Phase >= static_cast<uint8>(EFFXSpellPhase::Start) && Phase <= static_cast<uint8>(EFFXSpellPhase::Finish);
    }
}

FFXSpellCastChannel::FFXSpellCastChannel()
    : Reader(SectionName, SectionSize)
{
}

bool FFXSpellCastChannel::TryRead(TArray<FFFXSpellCast>& Out)
{
    TArray<FFFXSpellCast> Decoded;
    if (!Reader.IsPublished() || !Decode(Decoded)) return false;

    Out = MoveTemp(Decoded);
    return true;
}

bool FFXSpellCastChannel::Decode(TArray<FFFXSpellCast>& Out)
{
    const uint32 Layout = Reader.Layout();
    if (Layout != LayoutVersion)
    {
        ReportLayout(FString::Printf(TEXT("layout %u, expected %u"), Layout, LayoutVersion));
        return false;
    }

    const uint32 Count = Reader.Count();
    if (Count > MaxCasts)
    {
        ReportLayout(FString::Printf(TEXT("%u casts"), Count));
        return false;
    }

    Out.SetNum(Count);
    for (uint32 Index = 0; Index < Count; ++Index)
    {
        const int32 At          = OffCasts + static_cast<int32>(Index) * CastStride;
        const uint8 Phase       = Reader.ReadAt<uint8>(At + CastPhase);
        const uint8 TargetCount = Reader.ReadAt<uint8>(At + CastTargetCount);
        if (!IsPhase(Phase) || TargetCount > MaxTargets)
        {
            ReportLayout(FString::Printf(TEXT("phase %u with %u targets"), Phase, TargetCount));
            return false;
        }

        FFFXSpellCast& Cast = Out[Index];
        Cast.MagicId = Reader.ReadAt<int32>(At + CastMagicId);
        Cast.Phase   = static_cast<EFFXSpellPhase>(Phase);
        Cast.Counter = Reader.ReadAt<int32>(At + CastCounter);
        FFXBattleParticipantLayout::Read(Reader.BytesAt(At + OffCaster), Cast.Caster);

        Cast.Targets.SetNum(TargetCount);
        for (int32 Target = 0; Target < TargetCount; ++Target)
        {
            FFXBattleParticipantLayout::Read(Reader.BytesAt(At + OffCaster + (1 + Target) * FFXBattleParticipantLayout::Stride),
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
