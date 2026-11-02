#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectStandIn.h"
#include "Effects/FFXSpellCastChannel.h"
#include "Replacement/FFXReplacementMap.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXSpellHub.generated.h"

// Bot: One stand-in of one cast: PlacedOn is the chr it sits on, a target or the caster.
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

// Bot: What one spell rule spawns, and where and when.
struct FFFXSpellStandInRule
{
    FFFXEffectStandInSource Source;
    EFFXSpellPlaceOn PlaceOn = EFFXSpellPlaceOn::EachTarget;
    EFFXSpellStartAt StartAt = EFFXSpellStartAt::Hit;
    EFFXModelPoint   Anchor  = EFFXModelPoint::EffectCentre;
};

// Bot: Follows every spell FFX plays. Spawns each ReplacementMap spell rule's Niagara system or Replaced By actor on
// every target, or the caster, of a matching cast (every rule of its magic id its own) from the rule's StartAt, at the rule's model point as FFX places
// it on that model, follows it, and retires it when the cast ends or its rule changes.
UCLASS()
class FFXBRIDGE_API UFFXSpellHub : public UTickableWorldSubsystem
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
    // Bot: Shows the stand-ins of the cast's rules placed on PlacedOn: those on the caster when bCaster, on each target when bTarget.
    void Follow(const FFFXSpellCast& Cast, const FFFXSpellParticipant& PlacedOn, bool bCaster, bool bTarget, TSet<FFFXSpellStandInKey>& Present);
    // Bot: ffx.Spells.ShowPoints: the caster's points in cyan, the targets' in yellow.
    void DrawPoints(const FFFXSpellCast& Cast) const;
    // Bot: ffx.Spells.ShowPoints: logs each cast once, with its magic id and whether each participant's model has
    // its own Effect Centre.
    void DescribeOnce(const FFFXSpellCast& Cast);
    FTransform PlaceOn(const FFFXSpellParticipant& Participant, EFFXModelPoint Anchor);
    // Bot: Once per actor slot: a participant shown by a UE5 actor gets FFX's point, which fits FFX's model.
    void ReportUnmappedReplacement(const FFFXSpellParticipant& Participant, EFFXModelPoint Anchor);
    void RetireAbsent(const TSet<FFFXSpellStandInKey>& Present);
    static void Retire(const FFFXSpellStandInKey& Key, const FFXEffectStandIn& StandIn);

    FFXSpellCastChannel Channel;
    TArray<FFFXSpellCast> Casts;

    uint32 IndexedRevision = 0;
    TFFXEffectStandInRules<int32, FFFXSpellStandInRule> Rules;
    TSet<int32> ReportedUnmapped;
    TSet<TPair<uint8, int32>> Described;

    // Bot: By key, one per rule placed there, in the rules' order.
    TMap<FFFXSpellStandInKey, TArray<FFXEffectStandIn>> StandIns;
};
