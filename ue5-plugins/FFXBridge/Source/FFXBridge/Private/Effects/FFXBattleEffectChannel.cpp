#include "Effects/FFXBattleEffectChannel.h"

namespace
{
    const TCHAR*     BattleEffectSectionName   = TEXT("FFX_UE5_BattleEffects");
    constexpr uint32 BattleEffectLayoutVersion = 7;

    constexpr int32 OffEffects             = 16;
    constexpr int32 MaxEffects             = 64;
    constexpr int32 OffAnchor              = 40;
    constexpr int32 OffAttacker            = OffAnchor + FFXBattleParticipantLayout::Stride;
    constexpr int32 OffTargetCount         = OffAttacker + 1;
    constexpr int32 OffTargets             = OffAttacker + 2;
    constexpr int32 MaxBattleEffectTargets = 8;
    constexpr int32 OffCopy                = OffAttacker + 10;
    constexpr int32 OffCopyCount           = OffAttacker + 11;
    constexpr int32 OffHitCount            = OffAttacker + 12;
    constexpr int32 OffHits                = OffAttacker + 16;
    constexpr int32 MaxHits                = 8;
    constexpr int32 HitStride              = 20;
    constexpr int32 EffectStride           = OffHits + MaxHits * HitStride;
    constexpr uint8 NoAttacker             = 0xFF;

    constexpr int32 OffCharacters           = OffEffects + MaxEffects * EffectStride;
    constexpr int32 CharacterInvolved       = 0;
    constexpr int32 CharacterWeapon         = 2;
    constexpr int32 CharacterElements       = 4;
    constexpr int32 CharacterFlying         = 5;
    constexpr int32 CharacterGround         = 6;
    constexpr int32 CharacterParticipant    = 8;
    constexpr int32 CharacterBody           = CharacterParticipant + FFXBattleParticipantLayout::Stride;
    constexpr int32 CharacterStride         = CharacterBody + 16;
    constexpr int32 BattleEffectSectionSize = OffCharacters + FFXBattleEffectChannel::CharacterCount * CharacterStride;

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

bool FFXBattleEffectChannel::TryRead(TArray<FFFXBattleEffect>& Out, TArray<FFFXBattleEffectCharacter>& OutCharacters)
{
    return Reader.IsPublished() && Decode(Out, OutCharacters);
}

bool FFXBattleEffectChannel::Decode(TArray<FFFXBattleEffect>& Out, TArray<FFFXBattleEffectCharacter>& OutCharacters)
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
        FFXBattleParticipantLayout::Read(Reader.BytesAt(At + OffAnchor), Effect.Anchor);
        Effect.Copy      = Reader.ReadAt<uint8>(At + OffCopy);
        Effect.CopyCount = Reader.ReadAt<uint8>(At + OffCopyCount);
        DecodeOwner(At, Effect);
        DecodeHits(At, Effect);
    }

    OutCharacters.SetNum(CharacterCount);
    for (int32 Chr = 0; Chr < CharacterCount; ++Chr)
    {
        const int32 At = OffCharacters + Chr * CharacterStride;
        FFFXBattleEffectCharacter& Character = OutCharacters[Chr];
        Character.bInvolved = Reader.ReadAt<uint8>(At + CharacterInvolved) != 0;
        if (!Character.bInvolved) continue;

        Character.WeaponModel    = Reader.ReadAt<uint16>(At + CharacterWeapon);
        Character.WeaponElements = Reader.ReadAt<uint8>(At + CharacterElements);
        Character.bFlying        = Reader.ReadAt<uint8>(At + CharacterFlying) != 0;
        Character.Ground         = Reader.ReadAt<int8>(At + CharacterGround);
        FFXBattleParticipantLayout::Read(Reader.BytesAt(At + CharacterParticipant), Character.Participant);
        Character.Height         = Reader.ReadAt<float>(At + CharacterBody + 0);
        Character.Width          = Reader.ReadAt<float>(At + CharacterBody + 4);
        Character.SizeScale      = Reader.ReadAt<float>(At + CharacterBody + 8);
        Character.HoverHeight    = Reader.ReadAt<float>(At + CharacterBody + 12);
    }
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

void FFXBattleEffectChannel::DecodeHits(int32 At, FFFXBattleEffect& Effect) const
{
    Effect.HitCount = Reader.ReadAt<uint32>(At + OffHitCount);
    Effect.Hits.Reset();
    for (uint32 Number = Effect.HitCount > MaxHits ? Effect.HitCount - MaxHits : 0; Number < Effect.HitCount; ++Number)
    {
        const int32 Slot = At + OffHits + static_cast<int32>(Number % MaxHits) * HitStride;
        FFFXBattleEffectHitRecord& Hit = Effect.Hits.AddDefaulted_GetRef();
        Hit.Number     = Number;
        Hit.Target     = Reader.ReadAt<uint8>(Slot + 0);
        Hit.Reaction   = Reader.ReadAt<int8>(Slot + 1);
        Hit.Outcome    = Reader.ReadAt<int8>(Slot + 2);
        Hit.DamageMask = Reader.ReadAt<uint16>(Slot + 4);
        Hit.Hp         = Reader.ReadAt<int32>(Slot + 8);
        Hit.Mp         = Reader.ReadAt<int32>(Slot + 12);
        Hit.Ctb        = Reader.ReadAt<int32>(Slot + 16);
    }
}

void FFXBattleEffectChannel::ReportLayout(const FString& Problem)
{
    if (bReportedLayout) return;
    bReportedLayout = true;
    UE_LOG(LogTemp, Error, TEXT("[battle-effects] %s holds %s; rebuild the mod and the plugin together. No battle effect is spawned."),
           BattleEffectSectionName, *Problem);
}
