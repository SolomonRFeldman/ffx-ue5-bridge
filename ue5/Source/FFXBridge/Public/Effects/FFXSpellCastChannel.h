#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleCharacterLayout.h"
#include "Effects/FFXEffectContext.h"
#include "Effects/FFXEffectChannelReader.h"

// Bot: One spell cast, as the mod's SpellCastChannel.cs publishes it. (Caster, Counter) is the instance: the counter
// numbers the caster's casts. Caster and Targets are chrs, Targets in FFX's order; HitCount counts the hits FFX applied
// for the cast and Hits holds the newest of them, oldest first.
struct FFFXSpellCast
{
    int32                              MagicId = 0;
    EFFXSpellPhase                     Phase = EFFXSpellPhase::Start;
    int32                              Counter = 0;
    uint8                              Caster = 0;
    TArray<uint8, TInlineAllocator<8>> Targets;
    uint32                             HitCount = 0;
    FFFXEffectHitRecords               Hits;
};

// Bot: Reader for FFX_UE5_Spells: every spell FFX is playing, republished every game tick.
class FFXBRIDGE_API FFXSpellCastChannel
{
public:
    FFXSpellCastChannel();

    // Bot: Only while UFFXBridgeComponent::IsFrameFresh. False when FFX hasn't published or the layout is not this
    // reader's (logged once), leaving Out and OutCharacters as they were. OutCharacters is by chr.
    bool TryRead(TArray<FFFXSpellCast>& Out, TArray<FFFXBattleCharacterRecord>& OutCharacters);

private:
    bool Decode(TArray<FFFXSpellCast>& Out, TArray<FFFXBattleCharacterRecord>& OutCharacters);
    void ReportLayout(const FString& Problem);

    FFXEffectChannelReader Reader;
    bool bReportedLayout = false;
};
