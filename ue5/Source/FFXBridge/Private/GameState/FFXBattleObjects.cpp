#include "GameState/FFXBattleObjects.h"

#include "GameState/FFXBattleEffect.h"
#include "GameState/FFXBattleViews.h"
#include "GameState/FFXCombatant.h"
#include "GameState/FFXSpellCast.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXBattleObjects)

namespace
{
    // Bot: As a battle starts, FFX can still have the last one's enemies.
    bool IsSame(const FFFXCombatantRecord& Was, const FFFXCombatantRecord& Now)
    {
        return Was.ModelId == Now.ModelId || !FFXBattleRecords::IsEnemy(Now.Chr);
    }

    bool IsSame(const FFFXSpellCastRecord& Was, const FFFXSpellCastRecord& Now) { return Was.Caster == Now.Caster && Was.Counter == Now.Counter; }
    bool IsSame(const FFFXBattleEffectRecord& Was, const FFFXBattleEffectRecord& Now) { return Was.Instance == Now.Instance; }
}

void UFFXBattleObjects::Open(const FFFXBattleViews& InViews, const UFFXTableReader& InTables)
{
    Views = &InViews;
    Tables = &InTables;
}

void UFFXBattleObjects::Refresh()
{
    const auto IsNew = [](uint32& Seen, uint32 Revision)
    {
        const bool bNew = Seen != Revision;
        Seen = Revision;
        return bNew;
    };
    const bool bNewBattle = IsNew(BattleRevision, Views->Battle.GetRevision());
    const bool bNewCombatants = IsNew(CombatantsRevision, Views->Combatants.GetRevision());
    if (bNewBattle || bNewCombatants) ReadCombatants();
    if (IsNew(SpellsRevision, Views->Spells.GetRevision())) ReadSpells();
    if (IsNew(EffectsRevision, Views->Effects.GetRevision())) ReadEffects();
}

UFFXCombatant* UFFXBattleObjects::Find(int32 Number) const { return Known.FindRef(Number); }

UFFXCombatant* UFFXBattleObjects::FindFighting(int32 Number) const
{
    UFFXCombatant* Combatant = Find(Number);
    return Combatant && Combatant->bPresent ? Combatant : nullptr;
}

TArray<TObjectPtr<UFFXCombatant>> UFFXBattleObjects::FindAll(const TArray<int32>& Numbers) const
{
    TArray<TObjectPtr<UFFXCombatant>> Found;
    for (const int32 Number : Numbers)
    {
        if (UFFXCombatant* Combatant = Find(Number)) Found.Add(Combatant);
    }
    return Found;
}

void UFFXBattleObjects::ReadCombatants()
{
    Fighting.Reset();
    for (const TPair<int32, TObjectPtr<UFFXCombatant>>& Each : Known) Each.Value->bPresent = false;

    const bool bStarting = Views->Battle.Get().Phase == EFFXBattlePhase::Starting;
    if (bStarting && !bWasStarting) Known.Reset();
    bWasStarting = bStarting;

    for (const FFFXCombatantRecord& Record : Views->Combatants.Get().Combatants)
    {
        TObjectPtr<UFFXCombatant>& Combatant = Known.FindOrAdd(Record.Chr);
        if (!Combatant || !IsSame(*Combatant->Record, Record))
        {
            Combatant = NewObject<UFFXCombatant>(GetOuter());
            Combatant->Record = MakePimpl<FFFXCombatantRecord>();
        }
        *Combatant->Record = Record;
        Combatant->bPresent = Record.bInFight;
        if (Record.bInFight) Fighting.Add(Combatant);
    }
    for (const TPair<int32, TObjectPtr<UFFXCombatant>>& Each : Known) Each.Value->DefeatedBy = Find(Each.Value->Record->KilledBy);
}

void UFFXBattleObjects::ReadSpells()
{
    const TArray<TObjectPtr<UFFXSpellCast>> Before = MoveTemp(Spells);
    Spells.Reset();
    for (UFFXSpellCast* Spell : Before) Spell->bPresent = false;

    for (const FFFXSpellCastRecord& Record : Views->Spells.Get().Casts)
    {
        const TObjectPtr<UFFXSpellCast>* Playing = Before.FindByPredicate([&](const UFFXSpellCast* Each) { return IsSame(*Each->Record, Record); });
        UFFXSpellCast* Spell = Playing ? Playing->Get() : NewObject<UFFXSpellCast>(GetOuter());
        if (!Playing) Spell->Record = MakePimpl<FFFXSpellCastRecord>();
        *Spell->Record = Record;
        Spell->bPresent = true;
        Spell->Caster = Find(Record.Caster);
        Spell->Targets = FindAll(Record.Targets);
        AddNew(Spell->Hits, Record.Hits);
        Spells.Add(Spell);
    }
}

void UFFXBattleObjects::ReadEffects()
{
    const TArray<TObjectPtr<UFFXBattleEffect>> Before = MoveTemp(Effects);
    Effects.Reset();
    for (UFFXBattleEffect* Effect : Before) Effect->bPresent = false;

    for (const FFFXBattleEffectRecord& Record : Views->Effects.Get().Effects)
    {
        const TObjectPtr<UFFXBattleEffect>* Playing = Before.FindByPredicate([&](const UFFXBattleEffect* Each) { return IsSame(*Each->Record, Record); });
        UFFXBattleEffect* Effect = Playing ? Playing->Get() : NewObject<UFFXBattleEffect>(GetOuter());
        if (!Playing) Effect->Record = MakePimpl<FFFXBattleEffectRecord>();
        *Effect->Record = Record;
        Effect->bPresent = true;
        Effect->DrawnOn = Find(Record.DrawnOn);
        Effect->Attacker = Find(Record.Attacker);
        Effect->Targets = FindAll(Record.Targets);
        AddNew(Effect->Hits, Record.Hits);
        Effects.Add(Effect);
    }
}

void UFFXBattleObjects::AddNew(TArray<FFFXHit>& Hits, const TArray<FFFXHitRecord>& Records) const
{
    while (Hits.Num() < Records.Num()) Hits.Add(FFXBattleRecords::ToHit(Records[Hits.Num()], *Tables, *this));
}
