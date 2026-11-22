#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectChannel.h"
#include "Effects/FFXEffectContext.h"
#include "Effects/FFXBattleParticipant.h"
#include "Effects/FFXEffectRegistry.h"
#include "Effects/FFXEffectStandIn.h"
#include "FFXBridgeLink.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXBattleEffectHub.generated.h"

struct FFFXEffectRule;

// Bot: Follows every battle effect FFX plays into UFFXEffectRegistry, with its hits. Spawns each ReplacementMap battle
// effect rule's stand-in for a matching effect drawn on a character with a model (every rule covering it its own),
// and retires it when the effect ends or its rule changes.
UCLASS()
class FFXBRIDGE_API UFFXBattleEffectHub : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    // Bot: The battle effects as of the last FFX update the bridge selected.
    const TArray<FFFXBattleEffect>& GetEffects() const { return Effects; }

private:
    void Follow(UFFXEffectRegistry& Registry, const FFFXBattleEffect& Effect);
    // Bot: Every rule spawning something for the effect, at any of its rule keys, once each.
    static TArray<const FFFXEffectRule*> RulesFor(const FFFXBattleEffect& Effect);
    // Bot: ffx.BattleEffects.Log: logs each effect once as it starts, with its effNo and character.
    void DescribeOnce(const FFFXBattleEffect& Effect);
    // Bot: Adds the hits FFX applied since the last tick to the effect's, in order.
    void CollectHits(const FFFXBattleEffect& Effect);

    FFXBridgeLink Bridge;
    FFXBattleEffectChannel Channel;
    TArray<FFFXBattleEffect> Effects;
    TArray<FFFXBattleEffectCharacter> Characters;
    // Bot: By instance: how many of its hits have been collected, and those the channel still held then.
    TMap<int32, uint32> CollectedHitCount;
    TMap<int32, TArray<FFFXEffectHit>> HitsByInstance;

    FFXUnmappedPointReport UnmappedPoints;
    TSet<int32> Described;

    TFFXLiveEffects<int32> Live;
    TFFXEffectStandIns<int32> StandIns;
};
