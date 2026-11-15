#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectStandIn.h"
#include "Replacement/FFXReplacementMap.h"

// Bot: One ReplacementMap effect rule as it is listed at a key: what it spawns, whether it is on, and its place in its
// family's list.
struct FFFXEffectRule : FFFXEffectStandInSource
{
    bool bEnabled = true;
    int32 RuleIndex = INDEX_NONE;

    bool Spawns() const { return bEnabled && SpawnsAnything(); }
};

// Bot: One effect family's rules, enabled or not, by the FFX effect identity they key on, each once per key in map
// order. Every enabled rule at a key spawns its own stand-in there, side by side, as every actor replacement of a
// model does. The mod's suppression, the effect hubs and the FFX Effects tab all read it. Problems names what an
// enabled rule lists that no key can be made of.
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

    // Bot: The rules listing any of Keys, each once, in map order.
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

    // Bot: Every key an enabled rule lists: where FFX's effect is hidden.
    TArray<KeyType> EnabledKeys() const
    {
        TArray<KeyType> Keys;
        for (const TPair<KeyType, TArray<FFFXEffectRule>>& Listed : RulesByKey)
        {
            if (Listed.Value.ContainsByPredicate([](const FFFXEffectRule& Rule) { return Rule.bEnabled; })) Keys.Add(Listed.Key);
        }
        return Keys;
    }

    TArray<FString> Problems;

private:
    TMap<KeyType, TArray<FFFXEffectRule>> RulesByKey;
};

namespace FFXEffectRules
{
    FFXBRIDGE_API TFFXEffectRules<FFFXFieldEffectEntry> FieldEffects(const UFFXReplacementMap& Map);

    // Bot: By magic id.
    FFXBRIDGE_API TFFXEffectRules<int32> Spells(const UFFXReplacementMap& Map);

    // Bot: By FFXBattleEffectKey rule key.
    FFXBRIDGE_API TFFXEffectRules<int32> BattleEffects(const UFFXReplacementMap& Map);
}
