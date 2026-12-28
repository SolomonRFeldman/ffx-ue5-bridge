#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectContext.h"
#include "StandIns/FFXStandInClaims.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXEffectRegistry.generated.h"

class AActor;

// Bot: Names one live FFX effect for as long as FFX plays it: a level effect's fp entry in the loaded room, a spell
// cast, a battle effect instance. Once it ends the handle stops resolving, so it never reads a later effect.
struct FFXBRIDGE_API FFFXEffectHandle
{
    EFFXEffectFamily Family = EFFXEffectFamily::LevelEffect;
    int32 Id = INDEX_NONE;

    bool IsSet() const { return Id != INDEX_NONE; }
    bool operator==(const FFFXEffectHandle& Other) const { return Id == Other.Id && Family == Other.Family; }
};

inline uint32 GetTypeHash(const FFFXEffectHandle& Handle)
{
    return HashCombine(::GetTypeHash(Handle.Id), ::GetTypeHash(Handle.Family));
}

// Bot: What FFX's effect is this tick, as the game has it, and every hit it has applied while it played, oldest first.
struct FFXBRIDGE_API FFFXEffectState
{
    FFFXEffectContext Context;
    TArray<FFFXEffectHit> Hits;
};

// Bot: The FFX effects that stand-ins can be on, and the stand-in actors spawned for each. The spawners (UFFXSpellSpawner,
// UFFXBattleEffectSpawner, UFFXLevelEffectStandInSpawner) publish each tick, before TG_PostUpdateWork, where the effect components read it.
UCLASS()
class FFXBRIDGE_API UFFXEffectRegistry : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);

    // Bot: The effect Actor was spawned to stand in for; unset for any other actor.
    FFFXEffectHandle GetBoundEffect(const AActor* Actor) const;

    // Bot: The bound effect as its stand-in sees it: a spell stand-in's DrawnOn is the target it sits on. Null for an
    // actor that stands in for no effect, or once its effect ended; valid until the next update.
    const FFFXEffectState* GetBoundState(const AActor* Actor) const;

    // Bot: As a stand-in has begun play, and as it is about to be retired. One that destroyed itself leaves without it.
    TMulticastDelegate<void(AActor& StandIn, EFFXEffectFamily Family)> OnStandInAppeared;
    TMulticastDelegate<void(AActor& StandIn, EFFXEffectFamily Family)> OnStandInLeft;

    // Bot: Null once the effect ended.
    const FFFXEffectState* GetState(const FFFXEffectHandle& Effect) const;

    // Bot: Unset when no stand-in's rule lists it.
    FFFXEffectHandle FindLevelEffect(const UFFXLevelEffect& LevelEffect) const;

    // Bot: Every cast of the spell FFX is playing, by its magic id.
    TArray<FFFXEffectHandle> GetSpells(int32 MagicId) const;

    // Bot: Every battle effect FFX is playing by its number in Source, e.g. "chr/mon/m009" or "battle common".
    TArray<FFFXEffectHandle> GetBattleEffects(const FString& Source, int32 EffNo) const;

    // Bot: The actors standing in for Effect: those of Role, or all without one.
    TArray<AActor*> GetStandIns(const FFFXEffectHandle& Effect, TOptional<EFFXStandInRole> Role) const;

    // Bot: For the spawners.
    FFFXEffectHandle Begin(EFFXEffectFamily Family);
    void Publish(const FFFXEffectHandle& Effect, FFFXEffectState&& State);
    void End(const FFFXEffectHandle& Effect);
    // Bot: PlacedOn is the target chr a spell stand-in sits on, else INDEX_NONE.
    void Bind(AActor& Actor, const FFFXEffectHandle& Effect, int32 PlacedOn, bool bReplaces);
    // Bot: Also for an actor already destroyed.
    void Unbind(const TWeakObjectPtr<const AActor>& Actor);

private:
    struct FBinding
    {
        FFFXEffectHandle Effect;
        int32 PlacedOn = INDEX_NONE;
        bool bReplaces = true;
        // Bot: The effect's state with DrawnOn set to PlacedOn, copied once per publish rather than per reader.
        mutable FFFXEffectState PlacedState;
        mutable uint32 PlacedRevision = 0;
    };

    struct FLiveEffect
    {
        FFFXEffectState State;
        uint32 Revision = 0;
    };

    TArray<FFFXEffectHandle> Matching(TFunctionRef<bool(const FFFXEffectHandle&, const FFFXEffectContext&)> Predicate) const;

    int32 LastId = 0;
    uint32 LastRevision = 0;
    TMap<FFFXEffectHandle, FLiveEffect> LiveEffects;
    TMap<TWeakObjectPtr<const AActor>, FBinding> Bindings;
};

// Bot: One effect family's live effects in the registry, by the key the family's channel names them by: begun when
// first published, ended when they leave the channel.
template <typename KeyType>
class TFFXLiveEffects
{
public:
    FFFXEffectHandle Publish(UFFXEffectRegistry& Registry, EFFXEffectFamily Family, const KeyType& Key, FFFXEffectState&& State)
    {
        FFFXEffectHandle* Effect = HandleByKey.Find(Key);
        if (!Effect) Effect = &HandleByKey.Add(Key, Registry.Begin(Family));
        Registry.Publish(*Effect, MoveTemp(State));
        return *Effect;
    }

    void EndAllBut(UFFXEffectRegistry& Registry, const TSet<KeyType>& Present)
    {
        for (auto It = HandleByKey.CreateIterator(); It; ++It)
        {
            if (Present.Contains(It->Key)) continue;
            Registry.End(It->Value);
            It.RemoveCurrent();
        }
    }

private:
    TMap<KeyType, FFFXEffectHandle> HandleByKey;
};
