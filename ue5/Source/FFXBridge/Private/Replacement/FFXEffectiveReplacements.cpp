#include "Replacement/FFXEffectiveReplacements.h"

#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXWeaponOwners.h"
#include "Levels/FFXRoomRoles.h"
#include "Realization/FFXRealizedWeapon.h"

namespace
{
    // Bot: The first (highest) priority to claim a key owns it; stand-ins below it add nothing for that key.
    template <typename KeyType>
    class TKeyOwners
    {
    public:
        bool Owns(const KeyType& Key, int32 Priority) { return Priorities.FindOrAdd(Key, Priority) == Priority; }

    private:
        TMap<KeyType, int32> Priorities;
    };

    // Bot: One family of effect rules folded in across stand-ins: each replacing one's rules at the keys its
    // mod owns, and every addition's.
    template <typename KeyType>
    class TEffectRuleMerge
    {
    public:
        void Add(const TFFXEffectRules<KeyType>& OfStandIn, int32 Priority)
        {
            for (const KeyType& Key : OfStandIn.ListedKeys())
            {
                for (const FFFXEffectRule& Rule : OfStandIn.At(Key))
                {
                    if (Rule.bHides && !Owners.Owns(Key, Priority)) continue;
                    Merged.Add(Key, Rule);
                }
            }
        }

        TFFXEffectRules<KeyType> Merged;

    private:
        TKeyOwners<KeyType> Owners;
    };
}

FFXEffectiveReplacements FFXEffectiveReplacements::Merge(const TArray<FFXStandInAsset>& StandIns, const TArray<FFXRoomLevelAsset>& RoomLevels)
{
    FFXEffectiveReplacements Effective;
    TKeyOwners<FString> ModelOwners;
    TEffectRuleMerge<FFFXFieldEffectEntry> FieldEffects;
    TEffectRuleMerge<int32> Spells;
    TEffectRuleMerge<int32> BattleEffects;

    Effective.Suppression = FFXRoomRoles::KeptShapes(RoomLevels);
    TSet<FString> ReplacedModels;

    for (int32 Index = 0; Index < StandIns.Num(); ++Index)
    {
        const FFXStandInAsset& StandIn = StandIns[Index];
        const FFFXStandInClaims& Claims = StandIn.Summary.Claims;
        const bool bReplaces = Claims.Role == EFFXStandInRole::Replaces;
        for (const FString& Model : Claims.Models)
        {
            if (!bReplaces)
            {
                if (!StandIn.Summary.bClaimsOnly) Effective.ActorAdditions.Add({ Model, StandIn.Class, StandIn.Class });
                continue;
            }
            if (!ModelOwners.Owns(Model, StandIn.Priority)) continue;

            Effective.AddReplacement({ Model, StandIn.Spawned(), StandIn.Class });
            ReplacedModels.Add(Model);
        }

        TFFXEffectRules<FFFXFieldEffectEntry> FieldEffectsOfStandIn;
        TFFXEffectRules<int32> SpellsOfStandIn;
        TFFXEffectRules<int32> BattleEffectsOfStandIn;
        FFXEffectRules::AddFieldEffects(FieldEffectsOfStandIn, StandIn, Index);
        FFXEffectRules::AddSpells(SpellsOfStandIn, StandIn, Index);
        FFXEffectRules::AddBattleEffects(BattleEffectsOfStandIn, StandIn, Index);
        FieldEffects.Add(FieldEffectsOfStandIn, StandIn.Priority);
        Spells.Add(SpellsOfStandIn, StandIn.Priority);
        BattleEffects.Add(BattleEffectsOfStandIn, StandIn.Priority);
    }

    // Bot: Once every replacement is in, so a stand-in for a weapon or armor wins over the default whatever the load order.
    Effective.AddOwnedModels(ReplacedModels);

    Effective.FieldEffectRules  = MoveTemp(FieldEffects.Merged);
    Effective.SpellRules        = MoveTemp(Spells.Merged);
    Effective.BattleEffectRules = MoveTemp(BattleEffects.Merged);
    return Effective;
}

void FFXEffectiveReplacements::AddOwnedModels(const TSet<FString>& ReplacedModels)
{
    const TSoftClassPtr<AActor> RealizedWeapon(AFFXRealizedWeapon::StaticClass());
    for (const FFXWeaponOwners::FOwnedRange& Range : FFXWeaponOwners::OwnedRanges)
    {
        FString Owner;
        if (!FFXModelPath::ToPath(Range.OwnerModel, Owner) || !ReplacedModels.Contains(Owner)) continue;

        for (uint16 Owned = Range.FirstModel; Owned <= Range.LastModel; ++Owned)
        {
            FString Model;
            if (!FFXModelPath::ToPath(Owned, Model) || ReplacedModels.Contains(Model)) continue;

            if (Range.Look == FFXWeaponOwners::EOwnedLook::Realized) AddReplacement({ Model, RealizedWeapon, RealizedWeapon });
            else Suppression.AddUnique(TPair<FString, FString>(Model, FString()));
        }
    }
}

void FFXEffectiveReplacements::AddReplacement(const FFFXActorStandIn& Replacement)
{
    ActorReplacements.Add(Replacement);
    // Bot: An empty shape name tells the mod to match every shape in the model.
    Suppression.AddUnique(TPair<FString, FString>(Replacement.Model, FString()));
}
