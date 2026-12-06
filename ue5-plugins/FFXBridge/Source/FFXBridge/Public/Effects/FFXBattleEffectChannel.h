#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectRole.h"
#include "Effects/FFXBattleCharacterLayout.h"
#include "Effects/FFXEffectChannelReader.h"

// Bot: One live battle effect, as the mod's BattleEffectChannel.cs publishes it. Instance numbers it for as long as
// it plays; Source, Role and EffNo are its FFXBattleEffectKey identity; DrawnOn is the chr of the battle character it is
// drawn on (placed by the channel's character table), Copy which of the CopyCount characters FFX draws it on that is (in the order FFX first drew on them);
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
    uint8                 DrawnOn = 0;
    int32                 Copy = 0;
    int32                 CopyCount = 1;
    int32                 Attacker = INDEX_NONE;
    TArray<uint8, TInlineAllocator<8>> Targets;
    uint32                HitCount = 0;
    FFFXEffectHitRecords  Hits;
};

// Bot: Reader for FFX_UE5_BattleEffects: every live battle effect, republished every game tick.
class FFXBRIDGE_API FFXBattleEffectChannel
{
public:
    FFXBattleEffectChannel();

    // Bot: Only while UFFXBridgeComponent::IsFrameFresh. False when FFX hasn't published or the layout is not this
    // reader's (logged once). OutCharacters is by chr.
    bool TryRead(TArray<FFFXBattleEffect>& Out, TArray<FFFXBattleCharacterRecord>& OutCharacters);

private:
    bool Decode(TArray<FFFXBattleEffect>& Out, TArray<FFFXBattleCharacterRecord>& OutCharacters);
    void DecodeOwner(int32 At, FFFXBattleEffect& Effect) const;
    void ReportLayout(const FString& Problem);

    FFXEffectChannelReader Reader;
    bool bReportedLayout = false;
};
