#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "FFXBattleObjects.generated.h"

class FFFXBattleViews;
class UFFXBattleEffect;
class UFFXCombatant;
class UFFXSpellCast;
class UFFXTableReader;
struct FFFXHit;
struct FFFXHitRecord;

// Bot: Makes the battle subsystem's combatants, spells and effects, one object for each for as long as it exists, and has them say what
// FFX's latest records do.
UCLASS()
class UFFXBattleObjects : public UObject
{
    GENERATED_BODY()

public:
    void Open(const FFFXBattleViews& InViews, const UFFXTableReader& InTables);

    // Bot: Does nothing when FFX has sent nothing new.
    void Refresh();

    const TArray<TObjectPtr<UFFXCombatant>>& GetCombatants() const { return Fighting; }
    const TArray<TObjectPtr<UFFXSpellCast>>& GetSpells() const { return Spells; }
    const TArray<TObjectPtr<UFFXBattleEffect>>& GetEffects() const { return Effects; }

    // Bot: Anyone who can take part in this battle, or could, in the fight or not. Null for a number nobody has.
    UFFXCombatant* Find(int32 Number) const;
    // Bot: Null also for one who isn't in the fight.
    UFFXCombatant* FindFighting(int32 Number) const;
    TArray<TObjectPtr<UFFXCombatant>> FindAll(const TArray<int32>& Numbers) const;

private:
    void ReadCombatants();
    void ReadSpells();
    void ReadEffects();
    void AddNew(TArray<FFFXHit>& Hits, const TArray<FFFXHitRecord>& Records) const;

    const FFFXBattleViews* Views = nullptr;
    UPROPERTY(Transient)
    TObjectPtr<const UFFXTableReader> Tables;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UFFXCombatant>> Known;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UFFXCombatant>> Fighting;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UFFXSpellCast>> Spells;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UFFXBattleEffect>> Effects;

    bool bWasStarting = false;
    uint32 BattleRevision = 0;
    uint32 CombatantsRevision = 0;
    uint32 SpellsRevision = 0;
    uint32 EffectsRevision = 0;
};
