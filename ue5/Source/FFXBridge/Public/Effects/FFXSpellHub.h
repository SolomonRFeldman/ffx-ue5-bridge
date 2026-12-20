#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectRegistry.h"
#include "Effects/FFXEffectStandIn.h"
#include "FFXBridgeLink.h"
#include "Effects/FFXEffectHitCollector.h"
#include "Effects/FFXSpellCastChannel.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXSpellHub.generated.h"

// Bot: One stand-in of one cast: PlacedOn is the target it sits on.
struct FFFXSpellStandInKey
{
    uint8 Caster   = 0;
    int32 Counter  = 0;
    uint8 PlacedOn = 0;

    bool operator==(const FFFXSpellStandInKey& Other) const
    {
        return Caster == Other.Caster && Counter == Other.Counter && PlacedOn == Other.PlacedOn;
    }
};

inline uint32 GetTypeHash(const FFFXSpellStandInKey& Key)
{
    return HashCombine(HashCombine(::GetTypeHash(Key.Caster), ::GetTypeHash(Key.Counter)), ::GetTypeHash(Key.PlacedOn));
}

// Bot: Follows every spell FFX plays into UFFXEffectRegistry, by cast, with the hits FFX applied for it. Spawns each spell rule's stand-in
// on every target of a matching cast that has a model (every rule of its magic id its own) while the cast plays,
// and retires it when the cast ends or its rule changes.
UCLASS()
class FFXBRIDGE_API UFFXSpellHub : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    // Bot: The casts playing as of the last FFX update the bridge selected.
    const TArray<FFFXSpellCast>& GetCasts() const { return Casts; }

private:
    // Bot: Shows the stand-ins of the cast's rules on one of its targets.
    void Follow(const FFFXSpellCast& Cast, const FFFXEffectHandle& Effect, uint8 Target, TSet<FFFXSpellStandInKey>& Present);
    // Bot: ffx.Spells.Log: logs the cast's hits from From on.
    void LogHits(const FFFXSpellCast& Cast, int32 From) const;

    FFXBridgeLink Bridge;
    FFXSpellCastChannel Channel;
    TArray<FFFXSpellCast> Casts;
    TArray<FFFXBattleCharacterRecord> Characters;

    // Bot: Casts by (caster chr, counter).
    TFFXLiveEffects<TPair<uint8, int32>> Live;
    TFFXEffectHitCollector<TPair<uint8, int32>> Hits;
    TFFXEffectStandIns<FFFXSpellStandInKey> StandIns;
};
