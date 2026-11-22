#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectRole.h"
#include "Effects/FFXBattleParticipant.h"
#include "Effects/FFXEffectChannelReader.h"

// Bot: A hit FFX applied while an effect played, as the hit record has it; Number counts the effect's hits from 0.
struct FFFXBattleEffectHitRecord
{
    uint32 Number = 0;
    uint8  Target = 0;
    int8   Reaction = 0;
    int8   Outcome = 0;
    uint16 DamageMask = 0;
    int32  Hp = 0;
    int32  Mp = 0;
    int32  Ctb = 0;
};

// Bot: A battle character a live effect involves this tick: its participant, its weapon look (0xFFFF for none),
// that weapon's elements (EFFXElement bits), and its body as FFX's effects read it (the mod's BattleCharacterBody):
// Height, Width and HoverHeight in FFX units (HoverHeight along field y, which points down), SizeScale the larger of
// Height and Width over 18, Ground FFX's ground id 0-9 (-1 for none).
struct FFFXBattleEffectCharacter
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
};

// Bot: One live battle effect, as the mod's BattleEffectChannel.cs publishes it. Instance numbers it for as long as
// it plays; Source, Role and EffNo are its FFXBattleEffectKey identity; Anchor is the battle character it is drawn on,
// Copy which of the CopyCount characters FFX draws it on that is (in the order FFX first drew on them);
// Attacker (INDEX_NONE for none) and Targets are its owner's, by chr; HitCount counts the hits FFX applied while it
// played and Hits holds the newest of them, oldest first. With bHasTrail it has stretched a ribbon: TrailStart and
// TrailEnd are the newest points (FFX render space), TrailColour FFX's bytes.
struct FFFXBattleEffect
{
    int32                 Instance = 0;
    uint16                Source = 0;
    EFFXBattleEffectRole  Role = EFFXBattleEffectRole::Number;
    int32                 EffNo = 0;
    bool                  bHasTrail = false;
    FColor                TrailColour = FColor::White;
    FVector               TrailStart = FVector::ZeroVector;
    FVector               TrailEnd = FVector::ZeroVector;
    FFFXBattleParticipant Anchor;
    int32                 Copy = 0;
    int32                 CopyCount = 1;
    int32                 Attacker = INDEX_NONE;
    TArray<uint8, TInlineAllocator<8>> Targets;
    uint32                HitCount = 0;
    TArray<FFFXBattleEffectHitRecord, TInlineAllocator<8>> Hits;
};

// Bot: Reader for FFX_UE5_BattleEffects: every live battle effect, republished every game tick.
class FFXBRIDGE_API FFXBattleEffectChannel
{
public:
    FFXBattleEffectChannel();

    static constexpr int32 CharacterCount = 0x1F;

    // Bot: Only while UFFXBridgeComponent::IsFrameFresh. False when FFX hasn't published or the layout is not this
    // reader's (logged once). OutCharacters is by chr.
    bool TryRead(TArray<FFFXBattleEffect>& Out, TArray<FFFXBattleEffectCharacter>& OutCharacters);

private:
    bool Decode(TArray<FFFXBattleEffect>& Out, TArray<FFFXBattleEffectCharacter>& OutCharacters);
    void DecodeOwner(int32 At, FFFXBattleEffect& Effect) const;
    void DecodeHits(int32 At, FFFXBattleEffect& Effect) const;
    void ReportLayout(const FString& Problem);

    FFXEffectChannelReader Reader;
    bool bReportedLayout = false;
};
