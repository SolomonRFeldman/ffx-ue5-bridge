#include "GameState/FFXSpellCast.h"

#include "Effects/FFXEffectRegistry.h"
#include "Engine/World.h"
#include "GameState/FFXBattleRecords.h"
#include "GameState/FFXBattleSubsystem.h"
#include "GameState/FFXCombatant.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSpellCast)

const FFFXSpellCastRecord& UFFXSpellCast::GetRecord() const
{
    CastChecked<UFFXBattleSubsystem>(GetOuter())->Refresh();
    return *Record;
}

bool UFFXSpellCast::IsPresent() const
{
    GetRecord();
    return bPresent;
}

UFFXCombatant* UFFXSpellCast::GetCaster() const
{
    GetRecord();
    return Caster;
}

TArray<UFFXCombatant*> UFFXSpellCast::GetTargets() const
{
    GetRecord();
    return ObjectPtrDecay(Targets);
}

const TArray<FFFXHit>& UFFXSpellCast::GetHits() const
{
    GetRecord();
    return Hits;
}

TArray<AActor*> UFFXSpellCast::GetStandIns(bool bAdded) const
{
    if (!IsPresent()) return {};

    const UFFXEffectRegistry& Registry = *GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    for (const FFFXEffectHandle& Playing : Registry.GetSpells(Record->MagicId))
    {
        const FFFXEffectContext& Context = Registry.GetState(Playing)->Context;
        if (Context.Attacker.Chr == Record->Caster && Context.Instance == Record->Counter) return Registry.GetStandIns(Playing, bAdded ? EFFXStandInRole::Adds : EFFXStandInRole::Replaces);
    }
    return {};
}

int32 UFFXSpellCast::GetMagicId() const { return GetRecord().MagicId; }
EFFXSpellPhase UFFXSpellCast::GetPhase() const { return GetRecord().Phase; }
int32 UFFXSpellCast::GetCastNumber() const { return GetRecord().Counter; }
