#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;
class UNiagaraComponent;
class UNiagaraSystem;
class UWorld;

// Bot: What a replacement rule spawns in place of an FFX effect: a Niagara system or an actor, never both.
struct FFXBRIDGE_API FFFXEffectStandInSource
{
    FString Name;
    TSoftObjectPtr<UNiagaraSystem> Niagara;
    TSoftClassPtr<AActor> ReplacedBy;

    bool SpawnsAnything() const { return !Niagara.IsNull() || !ReplacedBy.IsNull(); }
    bool SpawnsBoth() const { return !Niagara.IsNull() && !ReplacedBy.IsNull(); }
    bool SpawnsSameAs(const FFFXEffectStandInSource& Other) const { return Niagara == Other.Niagara && ReplacedBy == Other.ReplacedBy; }
};

// Bot: What UE5 shows for one live FFX effect instance: its rule's Niagara system or Replaced By actor. One
// whose asset fails to load or spawn holds nothing, so the failure is reported once per instance.
class FFXBRIDGE_API FFXEffectStandIn
{
public:
    // Bot: Source must spawn exactly one of Niagara and ReplacedBy.
    static FFXEffectStandIn Spawn(UWorld& World, const FFFXEffectStandInSource& Source, const FTransform& Transform);

    bool IsSpawnedFrom(const FFFXEffectStandInSource& Other) const { return Source.SpawnsSameAs(Other); }
    bool HoldsAnything() const { return Niagara.IsValid() || Actor.IsValid(); }
    const FString& GetName() const { return Source.Name; }

    void Place(const FTransform& Transform) const;

    // Bot: Niagara stops emitting and goes once its live particles have; an actor goes at once.
    void Retire() const;

    void DestroyNow() const;

private:
    explicit FFXEffectStandIn(const FFFXEffectStandInSource& InSource) : Source(InSource) {}

    void SpawnNiagara(UWorld& World, const FTransform& Transform);
    void SpawnActor(UWorld& World, const FTransform& Transform);

    FFFXEffectStandInSource Source;
    TWeakObjectPtr<UNiagaraComponent> Niagara;
    TWeakObjectPtr<AActor> Actor;
};

// Bot: Replacement rules that spawn something, by the FFX effect identity they key on: every one at a key spawns, side
// by side, as every actor replacement of a model does. A rule setting both Niagara and Replaced By is reported and
// spawns nothing. RuleType carries its FFFXEffectStandInSource as Source, with whatever else its family places by.
template <typename KeyType, typename RuleType>
class TFFXEffectStandInRules
{
public:
    void Reset() { RulesByKey.Reset(); }

    // Bot: Tag prefixes the log lines, e.g. "[spells]"; KeyLabel names the key in them.
    void Add(const KeyType& Key, const FString& KeyLabel, const RuleType& Rule, const TCHAR* Tag)
    {
        if (!Rule.Source.SpawnsAnything()) return;
        if (Rule.Source.SpawnsBoth())
        {
            UE_LOG(LogTemp, Error, TEXT("%s '%s' (%s) sets both Niagara and Replaced By; nothing is spawned for it."), Tag, *Rule.Source.Name, *KeyLabel);
            return;
        }
        RulesByKey.FindOrAdd(Key).Add(Rule);
    }

    TConstArrayView<RuleType> Find(const KeyType& Key) const
    {
        const TArray<RuleType>* Rules = RulesByKey.Find(Key);
        return Rules ? TConstArrayView<RuleType>(*Rules) : TConstArrayView<RuleType>();
    }

private:
    TMap<KeyType, TArray<RuleType>> RulesByKey;
};
