#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectRegistry.h"
#include "Effects/FFXEffectStandIn.h"
#include "FFXBridgeLink.h"
#include "Effects/FFXLevelEffectInstanceChannel.h"
#include "Replacement/FFXReplacementKeys.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXLevelEffectHub.generated.h"

// Bot: Follows every fp entry of the loaded room into UFFXEffectRegistry. Spawns each level effect rule's
// stand-in wherever FFX runs one of its entries in the world (every rule listing an entry its own), and retires
// it when the entry stops running, leaves the channel or its rule changes. A later run spawns a fresh one.
UCLASS()
class FFXBRIDGE_API UFFXLevelEffectHub : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    // Bot: The room's fp entries as of the last FFX update the bridge selected.
    const FFFXLevelEffectSnapshot& GetSnapshot() const { return Snapshot; }

private:
    void Follow(UFFXEffectRegistry& Registry, const FFFXLevelEffectEntry& Key, const FFFXLevelEffectInstance& Instance);
    void LogBindings();

    FFXBridgeLink Bridge;
    FFXLevelEffectInstanceChannel Channel;
    FFFXLevelEffectSnapshot Snapshot;
    // Bot: ffx.LevelEffects.Log's last bindings: actor slot and bone by entry.
    TMap<FFFXLevelEffectEntry, TPair<int32, uint16>> LoggedBindings;

    TFFXLiveEffects<FFFXLevelEffectEntry> Live;
    TFFXEffectStandIns<FFFXLevelEffectEntry> StandIns;
};
