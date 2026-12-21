#include "Effects/FFXBattleEffectChannel.h"

namespace
{
    const TCHAR*     BattleEffectSectionName   = TEXT("FFX_UE5_BattleEffects");
    constexpr uint32 BattleEffectLayoutVersion = 9;

    constexpr int32 OffEffects             = 16;
    constexpr int32 MaxEffects             = 64;
    constexpr int32 OffDrawnOn             = 40;
    constexpr int32 OffAttacker            = 41;
    constexpr int32 OffTargetCount         = 42;
    constexpr int32 OffTargets             = 43;
    constexpr int32 MaxBattleEffectTargets = 8;
    constexpr int32 OffCopy                = 51;
    constexpr int32 OffCopyCount           = 52;
    constexpr int32 OffHits                = 56;
    constexpr int32 EffectStride           = OffHits + FFXEffectHitLayout::Size;
    constexpr uint8 NoAttacker             = 0xFF;

    constexpr int32 BattleEffectOffCharacters           = OffEffects + MaxEffects * EffectStride;
    constexpr int32 BattleEffectSectionSize = BattleEffectOffCharacters + FFXBattleCharacterLayout::Size;

    constexpr int32 EffectInstance = 0;
    constexpr int32 EffectEffNo    = 4;
    constexpr int32 EffectSource   = 8;
    constexpr int32 EffectHasTrail = 10;
    constexpr int32 EffectRole     = 11;
    constexpr int32 EffectColour   = 12;
    constexpr int32 EffectStart    = 16;
    constexpr int32 EffectEnd      = 28;
}

FFXBattleEffectChannel::FFXBattleEffectChannel()
    : Reader(BattleEffectSectionName, BattleEffectSectionSize)
{
}

bool FFXBattleEffectChannel::TryRead(TArray<FFFXBattleEffect>& Out, TArray<FFFXBattleCharacterRecord>& OutCharacters)
{
    return Reader.IsPublished() && Decode(Out, OutCharacters);
}

bool FFXBattleEffectChannel::Decode(TArray<FFFXBattleEffect>& Out, TArray<FFFXBattleCharacterRecord>& OutCharacters)
{
    const uint32 Layout = Reader.Layout();
    if (Layout != BattleEffectLayoutVersion)
    {
        ReportLayout(FString::Printf(TEXT("layout %u, expected %u"), Layout, BattleEffectLayoutVersion));
        return false;
    }

    const uint32 Count = Reader.Count();
    if (Count > MaxEffects)
    {
        ReportLayout(FString::Printf(TEXT("%u effects"), Count));
        return false;
    }

    Out.SetNum(Count);
    for (uint32 Index = 0; Index < Count; ++Index)
    {
        const int32 At = OffEffects + static_cast<int32>(Index) * EffectStride;
        FFFXBattleEffect& Effect = Out[Index];
        Effect.Instance = Reader.ReadAt<int32>(At + EffectInstance);
        Effect.EffNo    = Reader.ReadAt<int32>(At + EffectEffNo);
        Effect.Source   = Reader.ReadAt<uint16>(At + EffectSource);
        Effect.Role     = static_cast<EFFXBattleEffectRole>(Reader.ReadAt<uint8>(At + EffectRole));
        Effect.bHasTrail = Reader.ReadAt<uint8>(At + EffectHasTrail) != 0;
        if (Effect.bHasTrail)
        {
            const uint8* Colour = Reader.BytesAt(At + EffectColour);
            Effect.TrailColour = FColor(Colour[0], Colour[1], Colour[2], Colour[3]);
            Effect.TrailStart  = FVector(Reader.ReadAt<FVector3f>(At + EffectStart));
            Effect.TrailEnd    = FVector(Reader.ReadAt<FVector3f>(At + EffectEnd));
        }
        Effect.DrawnOn   = Reader.ReadAt<uint8>(At + OffDrawnOn);
        Effect.Copy      = Reader.ReadAt<uint8>(At + OffCopy);
        Effect.CopyCount = Reader.ReadAt<uint8>(At + OffCopyCount);
        DecodeOwner(At, Effect);
        FFXEffectHitLayout::Read(Reader, At + OffHits, Effect.HitCount, Effect.Hits);
    }

    FFXBattleCharacterLayout::ReadAll(Reader, BattleEffectOffCharacters, OutCharacters);
    return true;
}

void FFXBattleEffectChannel::DecodeOwner(int32 At, FFFXBattleEffect& Effect) const
{
    const uint8 Attacker = Reader.ReadAt<uint8>(At + OffAttacker);
    Effect.Attacker = Attacker == NoAttacker ? INDEX_NONE : Attacker;

    const int32 TargetCount = FMath::Min<int32>(Reader.ReadAt<uint8>(At + OffTargetCount), MaxBattleEffectTargets);
    Effect.Targets.SetNum(TargetCount);
    for (int32 Target = 0; Target < TargetCount; ++Target) Effect.Targets[Target] = Reader.ReadAt<uint8>(At + OffTargets + Target);
}

void FFXBattleEffectChannel::ReportLayout(const FString& Problem)
{
    if (bReportedLayout) return;
    bReportedLayout = true;
    UE_LOG(LogTemp, Error, TEXT("[battle-effects] %s holds %s; rebuild the mod and the plugin together. No battle effect is spawned."),
           BattleEffectSectionName, *Problem);
}
