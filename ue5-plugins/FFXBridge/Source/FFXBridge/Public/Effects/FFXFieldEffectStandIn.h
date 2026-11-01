#pragma once

#include "CoreMinimal.h"
#include "Replacement/FFXReplacementMap.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;
class UNiagaraComponent;
class UWorld;

// Bot: What UE5 shows for one running fp entry: its rule's Niagara system or Replaced By actor. One whose
// asset fails to load or spawn holds nothing, so the failure is reported once per run of the entry.
class FFXBRIDGE_API FFXFieldEffectStandIn
{
public:
    // Bot: Rule must set exactly one of Niagara and ReplacedBy.
    static FFXFieldEffectStandIn Spawn(UWorld& World, const FFFXFieldEffectReplacement& Rule, const FTransform& Transform);

    bool IsSpawnedFrom(const FFFXFieldEffectReplacement& Rule) const;
    bool HoldsAnything() const { return Niagara.IsValid() || Actor.IsValid(); }
    const FString& GetName() const { return Rule.Name; }

    void Place(const FTransform& Transform) const;

    // Bot: Niagara stops emitting and goes once its live particles have; an actor goes at once.
    void Retire() const;

    void DestroyNow() const;

private:
    explicit FFXFieldEffectStandIn(const FFFXFieldEffectReplacement& InRule) : Rule(InRule) {}

    void SpawnNiagara(UWorld& World, const FTransform& Transform);
    void SpawnActor(UWorld& World, const FTransform& Transform);

    FFFXFieldEffectReplacement Rule;
    TWeakObjectPtr<UNiagaraComponent> Niagara;
    TWeakObjectPtr<AActor> Actor;
};
