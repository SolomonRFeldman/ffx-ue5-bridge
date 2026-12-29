#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectRegistry.h"
#include "Effects/FFXEffectStandIn.h"
#include "FFXBridgeLink.h"
#include "Replacement/FFXReplacementKeys.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXLevelEffectStandInSpawner.generated.h"

class UFFXLevelEffect;
struct FFFXEffectRule;

// Bot: Spawns each level effect rule's stand-in wherever UFFXLevelSubsystem says FFX runs one of its entries in the world (every
// rule listing an entry its own), and retires it when the entry stops running, leaves the room or its rule changes. A later run
// spawns a fresh one.
UCLASS()
class UFFXLevelEffectStandInSpawner : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

private:
    void Follow(UFFXEffectRegistry& Registry, const FFFXLevelEffectEntry& Key, UFFXLevelEffect& Effect, TConstArrayView<FFFXEffectRule> Rules);

    FFXBridgeLink Bridge;
    TFFXLiveEffects<FFFXLevelEffectEntry> Live;
    TFFXEffectStandIns<FFFXLevelEffectEntry> StandIns;
};
