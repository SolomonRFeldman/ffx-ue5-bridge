#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXFieldEffectInstanceChannel.h"
#include "Effects/FFXFieldEffectStandIn.h"
#include "Replacement/FFXReplacementMap.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXFieldEffectHub.generated.h"

// Bot: One fp entry of one room; entry indices are per room, so the level is part of the identity.
struct FFFXFieldEffectEntryKey
{
    FString LevelName;
    uint16  Entry = 0;

    bool operator==(const FFFXFieldEffectEntryKey& Other) const { return Entry == Other.Entry && LevelName == Other.LevelName; }
};

inline uint32 GetTypeHash(const FFFXFieldEffectEntryKey& Key)
{
    return HashCombine(GetTypeHash(Key.LevelName), ::GetTypeHash(Key.Entry));
}

// Bot: Spawns each ReplacementMap field effect rule's Niagara system or Replaced By actor wherever FFX runs a
// matching fp entry, every matching rule its own, follows the entry's world matrix, and retires it when the entry stops running, leaves
// the channel or its rule changes. A later run spawns a fresh one.
UCLASS()
class FFXBRIDGE_API UFFXFieldEffectHub : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

private:
    // Bot: Rebuilds RulesByDefinition when the ReplacementMap has changed, reporting rules it can't follow.
    void RefreshRules();
    void Follow(const FFFXFieldEffectEntryKey& Key, const FFFXFieldEffectInstance& Instance);
    void RetireAbsent(const TSet<FFFXFieldEffectEntryKey>& Present);
    static void Retire(const FFFXFieldEffectEntryKey& Key, const FFXFieldEffectStandIn& StandIn);

    // Bot: UE5 world transform from FFX's field-space world matrix.
    static FTransform ToUnreal(const FMatrix& FieldMatrix);

    FFXFieldEffectInstanceChannel Channel;
    FFFXFieldEffectSnapshot Snapshot;

    uint32 IndexedRevision = 0;
    TMap<uint64, TArray<FFFXFieldEffectReplacement>> RulesByDefinition;

    // Bot: By entry, one per rule spawning for it, in the rules' order.
    TMap<FFFXFieldEffectEntryKey, TArray<FFXFieldEffectStandIn>> StandIns;
};
