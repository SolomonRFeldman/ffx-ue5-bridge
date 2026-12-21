#include "Effects/FFXSpellCastChannel.h"

namespace
{
    const TCHAR*     SpellSectionName   = TEXT("FFX_UE5_Spells");
    constexpr uint32 SpellLayoutVersion = 6;

    constexpr int32 OffCasts         = 16;
    constexpr int32 MaxCasts         = 4;
    constexpr int32 MaxSpellTargets  = 8;
    constexpr int32 CastPhase        = 0;
    constexpr int32 CastTargetCount  = 1;
    constexpr int32 CastCaster       = 2;
    constexpr int32 CastMagicId      = 4;
    constexpr int32 CastCounter      = 8;
    constexpr int32 CastTargets      = 12;
    constexpr int32 CastHits         = CastTargets + MaxSpellTargets;
    constexpr int32 CastStride       = CastHits + FFXEffectHitLayout::Size;
    constexpr int32 SpellCastOffCharacters    = OffCasts + MaxCasts * CastStride;
    constexpr int32 SpellSectionSize = SpellCastOffCharacters + FFXBattleCharacterLayout::Size;

    bool IsPhase(uint8 Phase)
    {
        return Phase >= static_cast<uint8>(EFFXSpellPhase::Start) && Phase <= static_cast<uint8>(EFFXSpellPhase::Finish);
    }
}

FFXSpellCastChannel::FFXSpellCastChannel()
    : Reader(SpellSectionName, SpellSectionSize)
{
}

bool FFXSpellCastChannel::TryRead(TArray<FFFXSpellCast>& Out, TArray<FFFXBattleCharacterRecord>& OutCharacters)
{
    TArray<FFFXSpellCast> Decoded;
    TArray<FFFXBattleCharacterRecord> DecodedCharacters;
    if (!Reader.IsPublished() || !Decode(Decoded, DecodedCharacters)) return false;

    Out = MoveTemp(Decoded);
    OutCharacters = MoveTemp(DecodedCharacters);
    return true;
}

bool FFXSpellCastChannel::Decode(TArray<FFFXSpellCast>& Out, TArray<FFFXBattleCharacterRecord>& OutCharacters)
{
    const uint32 Layout = Reader.Layout();
    if (Layout != SpellLayoutVersion)
    {
        ReportLayout(FString::Printf(TEXT("layout %u, expected %u"), Layout, SpellLayoutVersion));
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
        if (!IsPhase(Phase) || TargetCount > MaxSpellTargets)
        {
            ReportLayout(FString::Printf(TEXT("phase %u with %u targets"), Phase, TargetCount));
            return false;
        }

        FFFXSpellCast& Cast = Out[Index];
        Cast.MagicId = Reader.ReadAt<int32>(At + CastMagicId);
        Cast.Phase   = static_cast<EFFXSpellPhase>(Phase);
        Cast.Counter = Reader.ReadAt<int32>(At + CastCounter);
        Cast.Caster  = Reader.ReadAt<uint8>(At + CastCaster);
        Cast.Targets.SetNum(TargetCount);
        for (int32 Target = 0; Target < TargetCount; ++Target) Cast.Targets[Target] = Reader.ReadAt<uint8>(At + CastTargets + Target);
        FFXEffectHitLayout::Read(Reader, At + CastHits, Cast.HitCount, Cast.Hits);
    }

    FFXBattleCharacterLayout::ReadAll(Reader, SpellCastOffCharacters, OutCharacters);
    return true;
}

void FFXSpellCastChannel::ReportLayout(const FString& Problem)
{
    if (bReportedLayout) return;
    bReportedLayout = true;
    UE_LOG(LogTemp, Error, TEXT("[spells] %s holds %s; rebuild the mod and the plugin together. No spell is spawned."),
           SpellSectionName, *Problem);
}
