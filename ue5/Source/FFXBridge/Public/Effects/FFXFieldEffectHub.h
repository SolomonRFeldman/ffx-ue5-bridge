#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectRegistry.h"
#include "Effects/FFXEffectStandIn.h"
#include "FFXBridgeLink.h"
#include "Effects/FFXFieldEffectInstanceChannel.h"
#include "Replacement/FFXReplacementKeys.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXFieldEffectHub.generated.h"

// Bot: Follows every fp entry of the loaded room into UFFXEffectRegistry. Spawns each field effect rule's
// stand-in wherever FFX runs one of its entries in the world (every rule listing an entry its own), and retires
// it when the entry stops running, leaves the channel or its rule changes. A later run spawns a fresh one.
UCLASS()
class FFXBRIDGE_API UFFXFieldEffectHub : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    // Bot: The room's fp entries as of the last FFX update the bridge selected.
    const FFFXFieldEffectSnapshot& GetSnapshot() const { return Snapshot; }

private:
    void Follow(UFFXEffectRegistry& Registry, const FFFXFieldEffectEntry& Key, const FFFXFieldEffectInstance& Instance);
    void LogBindings();

    FFXBridgeLink Bridge;
    FFXFieldEffectInstanceChannel Channel;
    FFFXFieldEffectSnapshot Snapshot;
    // Bot: ffx.FieldEffects.Log's last bindings: actor slot and bone by entry.
    TMap<FFFXFieldEffectEntry, TPair<int32, uint16>> LoggedBindings;

    TFFXLiveEffects<FFFXFieldEffectEntry> Live;
    TFFXEffectStandIns<FFFXFieldEffectEntry> StandIns;
};
