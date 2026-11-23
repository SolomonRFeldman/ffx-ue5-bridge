#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectStandIn.h"
#include "Replacement/FFXReplacementKeys.h"

struct FFFXStandInClaims;
struct FFXStandInAsset;

// Bot: One stand-in's rule as it is listed at a key: its Blueprint, what it spawns (nothing for a claims-only one),
// whether it hides FFX's effect (an addition shows beside it), and which stand-in it is.
struct FFFXEffectRule : FFFXEffectStandInSource
{
    TSoftClassPtr<AActor> StandIn;
    bool bHides = true;
    int32 RuleIndex = INDEX_NONE;

};

// Bot: One effect family's rules by the FFX effect identity they key on, each once per key in stand-in order. Every
// rule at a key spawns its own stand-in there, side by side, as every actor replacement of a model does. The mod's
// suppression, the effect hubs and the FFX Effects tab all read it.
template <typename KeyType>
class TFFXEffectRules
{
public:
    void Add(const KeyType& Key, const FFFXEffectRule& Rule)
    {
        TArray<FFFXEffectRule>& Listed = RulesByKey.FindOrAdd(Key);
        if (!Listed.ContainsByPredicate([&Rule](const FFFXEffectRule& Each) { return Each.RuleIndex == Rule.RuleIndex; })) Listed.Add(Rule);
    }

    TConstArrayView<FFFXEffectRule> At(const KeyType& Key) const
    {
        const TArray<FFFXEffectRule>* Listed = RulesByKey.Find(Key);
        return Listed ? TConstArrayView<FFFXEffectRule>(*Listed) : TConstArrayView<FFFXEffectRule>();
    }

    // Bot: The rules listing any of Keys, each once, in stand-in order.
    TArray<const FFFXEffectRule*> Listing(TConstArrayView<KeyType> Keys) const
    {
        TArray<const FFFXEffectRule*> Listed;
        for (const KeyType& Key : Keys)
        {
            for (const FFFXEffectRule& Rule : At(Key))
            {
                if (!Listed.ContainsByPredicate([&Rule](const FFFXEffectRule* Each) { return Each->RuleIndex == Rule.RuleIndex; })) Listed.Add(&Rule);
            }
        }
        Listed.Sort([](const FFFXEffectRule& A, const FFFXEffectRule& B) { return A.RuleIndex < B.RuleIndex; });
        return Listed;
    }

    // Bot: Whether Rule is listed at Key.
    bool Lists(const FFFXEffectRule& Rule, const KeyType& Key) const
    {
        return At(Key).ContainsByPredicate([&Rule](const FFFXEffectRule& Each) { return Each.RuleIndex == Rule.RuleIndex; });
    }

    int32 NumKeys() const { return RulesByKey.Num(); }

    // Bot: Every key any rule lists.
    TArray<KeyType> ListedKeys() const
    {
        TArray<KeyType> Keys;
        RulesByKey.GetKeys(Keys);
        return Keys;
    }

    // Bot: Where FFX's effect is hidden: every key a replacing rule lists.
    TArray<KeyType> HiddenKeys() const
    {
        TArray<KeyType> Keys;
        for (const TPair<KeyType, TArray<FFFXEffectRule>>& Listed : RulesByKey)
        {
            if (Listed.Value.ContainsByPredicate([](const FFFXEffectRule& Rule) { return Rule.bHides; })) Keys.Add(Listed.Key);
        }
        return Keys;
    }

    // Bot: Every class a rule spawns, each once.
    TArray<FSoftObjectPath> SpawnedClasses() const
    {
        TArray<FSoftObjectPath> Classes;
        for (const TPair<KeyType, TArray<FFFXEffectRule>>& Listed : RulesByKey)
        {
            for (const FFFXEffectRule& Rule : Listed.Value)
            {
                if (Rule.SpawnsAnything()) Classes.AddUnique(Rule.ReplacedBy.ToSoftObjectPath());
            }
        }
        return Classes;
    }

private:
    TMap<KeyType, TArray<FFFXEffectRule>> RulesByKey;
};

// Bot: The rule one stand-in makes in each family, numbered RuleIndex, at every key it lists; a claim no key can be
// made of is skipped (ProblemsOf names it, for the Blueprint's validation).
namespace FFXEffectRules
{
    FFXBRIDGE_API TArray<FString> ProblemsOf(const FFFXStandInClaims& Claims);

    FFXBRIDGE_API void AddFieldEffects(TFFXEffectRules<FFFXFieldEffectEntry>& Rules, const FFXStandInAsset& StandIn, int32 RuleIndex);

    // Bot: By magic id.
    FFXBRIDGE_API void AddSpells(TFFXEffectRules<int32>& Rules, const FFXStandInAsset& StandIn, int32 RuleIndex);

    // Bot: By FFXBattleEffectKey rule key.
    FFXBRIDGE_API void AddBattleEffects(TFFXEffectRules<int32>& Rules, const FFXStandInAsset& StandIn, int32 RuleIndex);
}
