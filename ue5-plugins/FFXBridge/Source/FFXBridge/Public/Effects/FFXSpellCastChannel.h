#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleParticipant.h"
#include "Effects/FFXEffectContext.h"
#include "FFXSharedMemoryChannel.h"

// Bot: One spell cast, as the mod's SpellCastChannel.cs publishes it. (Caster.Chr, Counter) is
// the instance: the counter numbers the caster's casts.
struct FFFXSpellCast
{
    int32                        MagicId = 0;
    EFFXSpellPhase               Phase = EFFXSpellPhase::Start;
    int32                        Counter = 0;
    FFFXBattleParticipant         Caster;
    TArray<FFFXBattleParticipant> Targets;
};

// Bot: Seqlock reader for FFX_UE5_Spells: every spell FFX is playing, republished every game tick.
class FFXBRIDGE_API FFXSpellCastChannel
{
public:
    // Bot: False when FFX hasn't published, no consistent copy could be taken, or the layout is not this
    // reader's (logged once).
    bool TryRead(TArray<FFFXSpellCast>& Out);

private:
    bool Decode(TArray<FFFXSpellCast>& Out);
    void ReportLayout(const FString& Problem);

    FFXSharedMemoryChannel Section;
    TArray<uint8> Copy;
    bool bReportedLayout = false;
};
