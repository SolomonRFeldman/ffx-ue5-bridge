#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleParticipant.h"
#include "Effects/FFXEffectChannelReader.h"

// Bot: A hit FFX applied while an effect played, as the hit record has it; Number counts the effect's hits from 0.
struct FFFXEffectHitRecord
{
    uint32 Number = 0;
    uint8  Target = 0;
    int8   Outcome = 0;
    uint16 DamageMask = 0;
    int32  Hp = 0;
    int32  Mp = 0;
    int32  Ctb = 0;
};

using FFFXEffectHitRecords = TArray<FFFXEffectHitRecord, TInlineAllocator<8>>;

// Bot: A battle character a channel's live effects involve this tick: its participant, its weapon look (0xFFFF for
// none), that weapon's elements (EFFXElement bits), and its body as FFX's effects read it (the mod's
// BattleCharacterBody): Height, Width and HoverHeight in FFX units (HoverHeight along field y, which points down),
// SizeScale the larger of Height and Width over 18, Ground FFX's ground id 0-9 (-1 for none). Home is its formation
// position in FFX render space, with bHasHome; KilledBy the chr that killed it (0xFF while alive).
struct FFFXBattleCharacterRecord
{
    bool                  bInvolved = false;
    uint16                WeaponModel = 0xFFFF;
    uint8                 WeaponElements = 0;
    bool                  bFlying = false;
    int8                  Ground = -1;
    FFFXBattleParticipant Participant;
    float                 Height = 0.f;
    float                 Width = 0.f;
    float                 SizeScale = 0.f;
    float                 HoverHeight = 0.f;
    bool                  bHasHome = false;
    FVector               Home = FVector::ZeroVector;
    uint8                 KilledBy = 0xFF;
    bool                  bOverkilled = false;
};

// Bot: Every battle character by chr, as the mod's BattleCharacterLayout writes them after a channel's effects.
namespace FFXBattleCharacterLayout
{
    inline constexpr int32 CharacterCount = 0x1F;
    inline constexpr int32 Stride = 8 + FFXBattleParticipantLayout::Stride + 16 + 16;
    inline constexpr int32 Size = CharacterCount * Stride;

    FFXBRIDGE_API void ReadAll(const FFXEffectChannelReader& Reader, int32 At, TArray<FFFXBattleCharacterRecord>& Out);
}

// Bot: An effect's hits as the mod's EffectHitLayout writes them: the count, then the newest of them.
namespace FFXEffectHitLayout
{
    inline constexpr int32 MaxHits = 8;
    inline constexpr int32 HitStride = 16;
    inline constexpr int32 Size = 4 + MaxHits * HitStride;

    FFXBRIDGE_API void Read(const FFXEffectChannelReader& Reader, int32 At, uint32& OutCount, FFFXEffectHitRecords& Out);
}
