#include "Effects/FFXBattleEffectChannel.h"

namespace
{
    const TCHAR*     SectionName   = TEXT("FFX_UE5_BattleEffects");
    constexpr uint32 LayoutVersion = 6;
    constexpr int32  ReadAttempts  = 4;

    constexpr int32 OffSequence  = 0;
    constexpr int32 OffLayout    = 4;
    constexpr int32 OffCount     = 8;
    constexpr int32 OffEffects   = 16;
    constexpr int32 MaxEffects   = 64;
    constexpr int32 OffAnchor    = 40;
    constexpr int32 OffAttacker  = OffAnchor + FFXBattleParticipantLayout::Stride;
    constexpr int32 OffTargetCount = OffAttacker + 1;
    constexpr int32 OffTargets   = OffAttacker + 2;
    constexpr int32 MaxTargets   = 8;
    constexpr int32 OffCopy      = OffAttacker + 10;
    constexpr int32 OffCopyCount = OffAttacker + 11;
    constexpr int32 OffHitCount  = OffAttacker + 12;
    constexpr int32 OffHits      = OffAttacker + 16;
    constexpr int32 MaxHits      = 8;
    constexpr int32 HitStride    = 20;
    constexpr int32 EffectStride = OffHits + MaxHits * HitStride;
    constexpr uint8 NoAttacker   = 0xFF;

    constexpr int32 OffCharacters        = OffEffects + MaxEffects * EffectStride;
    constexpr int32 CharacterInvolved    = 0;
    constexpr int32 CharacterWeapon      = 2;
    constexpr int32 CharacterElements    = 4;
    constexpr int32 CharacterFlying      = 5;
    constexpr int32 CharacterGround      = 6;
    constexpr int32 CharacterParticipant = 8;
    constexpr int32 CharacterBody        = CharacterParticipant + FFXBattleParticipantLayout::Stride;
    constexpr int32 CharacterStride      = CharacterBody + 16;
    constexpr int32 SectionSize  = OffCharacters + FFXBattleEffectChannel::CharacterCount * CharacterStride;

    constexpr int32 EffectInstance = 0;
    constexpr int32 EffectEffNo    = 4;
    constexpr int32 EffectSource   = 8;
    constexpr int32 EffectHasTrail = 10;
    constexpr int32 EffectRole     = 11;
    constexpr int32 EffectColour   = 12;
    constexpr int32 EffectStart    = 16;
    constexpr int32 EffectEnd      = 28;

    template <typename T>
    T ReadAt(const TArray<uint8>& Bytes, int32 Offset)
    {
        T Value;
        FMemory::Memcpy(&Value, Bytes.GetData() + Offset, sizeof(T));
        return Value;
    }
}

bool FFXBattleEffectChannel::TryRead(TArray<FFFXBattleEffect>& Out, TArray<FFFXBattleEffectCharacter>& OutCharacters)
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
        return Decode(Out, OutCharacters);
    }
    return false;
}

bool FFXBattleEffectChannel::Decode(TArray<FFFXBattleEffect>& Out, TArray<FFFXBattleEffectCharacter>& OutCharacters)
{
    const uint32 Layout = ReadAt<uint32>(Copy, OffLayout);
    if (Layout != LayoutVersion)
    {
        ReportLayout(FString::Printf(TEXT("layout %u, expected %u"), Layout, LayoutVersion));
        return false;
    }

    const uint32 Count = ReadAt<uint32>(Copy, OffCount);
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
        Effect.Instance = ReadAt<int32>(Copy, At + EffectInstance);
        Effect.EffNo    = ReadAt<int32>(Copy, At + EffectEffNo);
        Effect.Source   = ReadAt<uint16>(Copy, At + EffectSource);
        Effect.Role     = static_cast<EFFXBattleEffectRole>(ReadAt<uint8>(Copy, At + EffectRole));
        Effect.bHasTrail = ReadAt<uint8>(Copy, At + EffectHasTrail) != 0;
        if (Effect.bHasTrail)
        {
            const uint8* Colour = Copy.GetData() + At + EffectColour;
            Effect.TrailColour = FColor(Colour[0], Colour[1], Colour[2], Colour[3]);
            Effect.TrailStart  = FVector(ReadAt<FVector3f>(Copy, At + EffectStart));
            Effect.TrailEnd    = FVector(ReadAt<FVector3f>(Copy, At + EffectEnd));
        }
        FFXBattleParticipantLayout::Read(Copy.GetData() + At + OffAnchor, Effect.Anchor);
        Effect.Copy      = ReadAt<uint8>(Copy, At + OffCopy);
        Effect.CopyCount = ReadAt<uint8>(Copy, At + OffCopyCount);
        DecodeOwner(At, Effect);
        DecodeHits(At, Effect);
    }

    OutCharacters.SetNum(CharacterCount);
    for (int32 Chr = 0; Chr < CharacterCount; ++Chr)
    {
        const int32 At = OffCharacters + Chr * CharacterStride;
        FFFXBattleEffectCharacter& Character = OutCharacters[Chr];
        Character.bInvolved = ReadAt<uint8>(Copy, At + CharacterInvolved) != 0;
        if (!Character.bInvolved) continue;

        Character.WeaponModel    = ReadAt<uint16>(Copy, At + CharacterWeapon);
        Character.WeaponElements = ReadAt<uint8>(Copy, At + CharacterElements);
        Character.bFlying        = ReadAt<uint8>(Copy, At + CharacterFlying) != 0;
        Character.Ground         = ReadAt<int8>(Copy, At + CharacterGround);
        FFXBattleParticipantLayout::Read(Copy.GetData() + At + CharacterParticipant, Character.Participant);
        Character.Height         = ReadAt<float>(Copy, At + CharacterBody + 0);
        Character.Width          = ReadAt<float>(Copy, At + CharacterBody + 4);
        Character.SizeScale      = ReadAt<float>(Copy, At + CharacterBody + 8);
        Character.HoverHeight    = ReadAt<float>(Copy, At + CharacterBody + 12);
    }
    return true;
}

void FFXBattleEffectChannel::DecodeOwner(int32 At, FFFXBattleEffect& Effect) const
{
    const uint8 Attacker = ReadAt<uint8>(Copy, At + OffAttacker);
    Effect.Attacker = Attacker == NoAttacker ? INDEX_NONE : Attacker;

    const int32 TargetCount = FMath::Min<int32>(ReadAt<uint8>(Copy, At + OffTargetCount), MaxTargets);
    Effect.Targets.SetNum(TargetCount);
    for (int32 Target = 0; Target < TargetCount; ++Target) Effect.Targets[Target] = ReadAt<uint8>(Copy, At + OffTargets + Target);
}

void FFXBattleEffectChannel::DecodeHits(int32 At, FFFXBattleEffect& Effect) const
{
    Effect.HitCount = ReadAt<uint32>(Copy, At + OffHitCount);
    Effect.Hits.Reset();
    for (uint32 Number = Effect.HitCount > MaxHits ? Effect.HitCount - MaxHits : 0; Number < Effect.HitCount; ++Number)
    {
        const int32 Slot = At + OffHits + static_cast<int32>(Number % MaxHits) * HitStride;
        FFFXBattleEffectHitRecord& Hit = Effect.Hits.AddDefaulted_GetRef();
        Hit.Number     = Number;
        Hit.Target     = ReadAt<uint8>(Copy, Slot + 0);
        Hit.Reaction   = ReadAt<int8>(Copy, Slot + 1);
        Hit.Outcome    = ReadAt<int8>(Copy, Slot + 2);
        Hit.DamageMask = ReadAt<uint16>(Copy, Slot + 4);
        Hit.Hp         = ReadAt<int32>(Copy, Slot + 8);
        Hit.Mp         = ReadAt<int32>(Copy, Slot + 12);
        Hit.Ctb        = ReadAt<int32>(Copy, Slot + 16);
    }
}

void FFXBattleEffectChannel::ReportLayout(const FString& Problem)
{
    if (bReportedLayout) return;
    bReportedLayout = true;
    UE_LOG(LogTemp, Error, TEXT("[battle-effects] %s holds %s; rebuild the mod and the plugin together. No battle effect is spawned."),
           SectionName, *Problem);
}
