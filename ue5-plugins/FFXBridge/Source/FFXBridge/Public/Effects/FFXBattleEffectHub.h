#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectChannel.h"
#include "Effects/FFXEffectContext.h"
#include "Effects/FFXBattleParticipant.h"
#include "Effects/FFXEffectStandIn.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXBattleEffectHub.generated.h"

// Bot: What one battle effect rule spawns, and on which of the character's points. RuleIndex is its place in the map,
// so a rule listing both an effect's number and its role spawns once on it.
struct FFFXBattleEffectStandInRule
{
    FFFXEffectStandInSource Source;
    EFFXModelPoint Anchor = EFFXModelPoint::BattleEffect;
    int32 RuleIndex = INDEX_NONE;
};

// Bot: Follows every battle effect FFX plays. Spawns each ReplacementMap battle effect rule's Niagara system or
// Replaced By actor on the character a matching effect is drawn on (every rule covering it its own), at the rule's model
// point as FFX places it on that model, follows it, tells it what FFX's effect knows (FFFXEffectContext) and
// each hit FFX applies, and retires it when the effect ends or its rule changes.
UCLASS()
class FFXBRIDGE_API UFFXBattleEffectHub : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

private:
    // Bot: Rebuilds Rules when the ReplacementMap has changed, reporting rules it can't follow.
    void RefreshRules();
    void Follow(const FFFXBattleEffect& Effect);
    // Bot: Every rule spawning something for the effect, with the rule key it is at.
    TArray<TPair<int32, const FFFXBattleEffectStandInRule*>, TInlineAllocator<4>> RulesFor(const FFFXBattleEffect& Effect) const;
    // Bot: ffx.BattleEffects.Log: logs each effect once as it starts, with its effNo and character.
    void DescribeOnce(const FFFXBattleEffect& Effect);
    // Bot: Hits FFX applied since the last tick go to each of the effect's stand-ins, in order.
    void DeliverHits(const FFFXBattleEffect& Effect, const FFFXEffectContext& Context, TConstArrayView<FFXEffectStandIn> Shown);
    void RetireAbsent(const TSet<int32>& Present);
    void Retire(int32 Instance, const FFXEffectStandIn& StandIn);

    FFXBattleEffectChannel Channel;
    TArray<FFFXBattleEffect> Effects;
    TArray<FFFXBattleEffectCharacter> Characters;
    // Bot: By instance: how many of its hits have been delivered, and what its stand-ins were last told.
    TMap<int32, uint32> DeliveredHits;
    TMap<int32, FFFXEffectContext> Contexts;

    uint32 IndexedRevision = 0;
    // Bot: Keyed by FFXBattleEffectKey rule keys.
    TFFXEffectStandInRules<int32, FFFXBattleEffectStandInRule> Rules;
    FFXModelPointPlacer Placer;
    TSet<int32> Described;

    // Bot: By instance, one per rule spawning for it, in the rules' order.
    TMap<int32, TArray<FFXEffectStandIn>> StandIns;
};
