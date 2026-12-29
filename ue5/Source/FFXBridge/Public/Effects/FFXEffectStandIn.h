#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;
class UFFXEffectRegistry;
struct FFFXEffectHandle;
class UWorld;

// Bot: What a stand-in's rule spawns for an FFX effect, and whether it hides FFX's own (an addition shows beside it).
struct FFXBRIDGE_API FFFXEffectStandInSource
{
    TSoftClassPtr<AActor> ReplacedBy;
    bool bHides = true;

    bool SpawnsAnything() const { return !ReplacedBy.IsNull(); }
    bool SpawnsSameAs(const FFFXEffectStandInSource& Other) const { return ReplacedBy == Other.ReplacedBy && bHides == Other.bHides; }
};

// Bot: The actor UE5 shows for one live FFX effect instance: its rule's Replaced By, spawned bound to its effect in
// UFFXEffectRegistry. It follows, plays and hears the effect itself with UFFXEffectPlacementComponent,
// UFFXEffectNiagaraComponent and UFFXEffectStateComponent, as an actor replacement uses its own components. One whose
// class fails to load or spawn holds nothing, so the failure is reported once per instance.
class FFXBRIDGE_API FFXEffectStandIn
{
public:
    // Bot: PlacedOn is the target chr a spell stand-in sits on, else INDEX_NONE.
    static FFXEffectStandIn Spawn(UWorld& World, const FFFXEffectStandInSource& Source, const FFFXEffectHandle& Effect, int32 PlacedOn);

    bool IsSpawnedFrom(const FFFXEffectStandInSource& Other) const { return Source.SpawnsSameAs(Other); }

    // Bot: Unbinds it from its effect and retires it as an actor replacement's actor (FFXStandInRetirement).
    void Retire() const;

    // Bot: For a world going away, which takes the registry with it.
    void DestroyNow() const;

private:
    explicit FFXEffectStandIn(const FFFXEffectStandInSource& InSource) : Source(InSource) {}

    FFFXEffectStandInSource Source;
    TWeakObjectPtr<AActor> Actor;
    TWeakObjectPtr<UFFXEffectRegistry> Registry;
};

// Bot: One stand-in an FFX effect instance should have: what spawns, and the target chr a spell stand-in sits on,
// else INDEX_NONE.
struct FFFXWantedStandIn
{
    const FFFXEffectStandInSource* Source = nullptr;
    int32 PlacedOn = INDEX_NONE;
};

// Bot: One effect family's stand-ins, by the FFX effect instance they replace: one per rule spawning for it.
template <typename KeyType>
class TFFXEffectStandIns
{
public:
    // Bot: Keeps one stand-in per entry of Wanted for Key, in order, standing in for Effect: each spawned the first time,
    // or anew when the rule in its place now spawns something else; the rest of Key's retire.
    void Keep(UWorld& World, const KeyType& Key, TConstArrayView<FFFXWantedStandIn> Wanted, const FFFXEffectHandle& Effect)
    {
        if (Wanted.IsEmpty())
        {
            Retire(Key);
            return;
        }

        // Bot: What goes is told of before what takes its place.
        TArray<FFXEffectStandIn>& Shown = StandIns.FindOrAdd(Key);
        while (Shown.Num() > Wanted.Num()) Shown.Pop().Retire();
        for (int32 Index = 0; Index < Wanted.Num(); ++Index)
        {
            const FFFXWantedStandIn& Want = Wanted[Index];
            const bool bShown = Shown.IsValidIndex(Index);
            if (bShown && Shown[Index].IsSpawnedFrom(*Want.Source)) continue;

            if (bShown) Shown[Index].Retire();
            FFXEffectStandIn Spawned = FFXEffectStandIn::Spawn(World, *Want.Source, Effect, Want.PlacedOn);
            if (bShown) Shown[Index] = MoveTemp(Spawned);
            else Shown.Add(MoveTemp(Spawned));
        }
    }

    void Retire(const KeyType& Key)
    {
        if (const TArray<FFXEffectStandIn>* Shown = StandIns.Find(Key))
        {
            for (const FFXEffectStandIn& StandIn : *Shown) StandIn.Retire();
            StandIns.Remove(Key);
        }
    }

    // Bot: Retires the stand-ins of instances no longer in their channel.
    void RetireAllBut(const TSet<KeyType>& Present)
    {
        for (auto It = StandIns.CreateIterator(); It; ++It)
        {
            if (Present.Contains(It->Key)) continue;
            for (const FFXEffectStandIn& StandIn : It->Value) StandIn.Retire();
            It.RemoveCurrent();
        }
    }

    void DestroyAll()
    {
        for (const TPair<KeyType, TArray<FFXEffectStandIn>>& Shown : StandIns)
        {
            for (const FFXEffectStandIn& StandIn : Shown.Value) StandIn.DestroyNow();
        }
        StandIns.Reset();
    }

private:
    TMap<KeyType, TArray<FFXEffectStandIn>> StandIns;
};
