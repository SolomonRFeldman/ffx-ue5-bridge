#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectHits.h"
#include "Effects/FFXEffectRegistry.h"
#include "Effects/FFXEffectStandIn.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXBattleEffectSpawner.generated.h"

struct FFFXBattleEffectRecord;
struct FFFXEffectRule;

// Bot: Spawns each battle effect stand-in for the effects it claims in UFFXBattleSubsystem that play on a character with a model,
// retires it when the effect ends or something else claims it, and publishes the effects to UFFXEffectRegistry for the stand-ins'
// components.
UCLASS()
class UFFXBattleEffectSpawner : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

private:
    // Bot: Every rule spawning something for the effect, at any of its rule keys, once each.
    static TArray<const FFFXEffectRule*> RulesFor(const FFFXBattleEffectRecord& Effect);
    // Bot: ffx.BattleEffects.Log: logs each effect once as it starts.
    void DescribeOnce(const FFFXBattleEffectRecord& Effect, const FFFXEffectContext& Context);

    TSet<int32> Described;
    TFFXLiveEffects<int32> Live;
    TFFXEffectHits<int32> Hits;
    TFFXEffectStandIns<int32> StandIns;
};
