#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Algo/Count.h"
#include "GameFramework/Actor.h"

// Bot: Edits to rules that each name one key (an actor replacement its model, a spell rule its magic id). As an
// actor's Replaced By, a key's stand-ins add up, each spawning its own; dropping the last leaves the key hidden.
// TPolicy gives FRule, FKey, IsAt(Rule, Key) and Init(Rule, Key, Name). Each says whether it changed anything.
template <typename TPolicy>
struct TFFXOneKeyRuleEdits
{
    using FRule = typename TPolicy::FRule;
    using FKey  = typename TPolicy::FKey;

    // Bot: A rule at Key spawning ReplacedBy, set to bEnabled: the one spawning it already, else one only hiding, else
    // a new one named Name.
    static bool AddStandIn(TArray<FRule>& Rules, const FKey& Key, const FString& Name, const TSoftClassPtr<AActor>& ReplacedBy, bool bEnabled)
    {
        FRule* Rule = Rules.FindByPredicate([&](const FRule& Each) { return TPolicy::IsAt(Each, Key) && Each.ReplacedBy == ReplacedBy; });
        if (Rule && Rule->bEnabled == bEnabled) return false;
        if (!Rule) Rule = Rules.FindByPredicate([&](const FRule& Each) { return TPolicy::IsAt(Each, Key) && Each.ReplacedBy.IsNull(); });
        if (!Rule)
        {
            Rule = &Rules.AddDefaulted_GetRef();
            TPolicy::Init(*Rule, Key, Name);
        }
        Rule->ReplacedBy = ReplacedBy;
        Rule->bEnabled   = bEnabled;
        return true;
    }

    // Bot: Drops Key's rules spawning ReplacedBy; Key's last one stays, only hiding.
    static bool RemoveStandIn(TArray<FRule>& Rules, const FKey& Key, const TSoftClassPtr<AActor>& ReplacedBy)
    {
        bool bChanged = false;
        for (int32 Index = Rules.Num() - 1; Index >= 0; --Index)
        {
            if (!TPolicy::IsAt(Rules[Index], Key) || Rules[Index].ReplacedBy != ReplacedBy) continue;

            bChanged = true;
            if (Algo::CountIf(Rules, [&Key](const FRule& Each) { return TPolicy::IsAt(Each, Key); }) > 1) Rules.RemoveAt(Index);
            else                                                                                       Rules[Index].ReplacedBy.Reset();
        }
        return bChanged;
    }

    // Bot: Leaves Key one enabled rule, which only hides: its first, else a new one named Name.
    static bool HideOnly(TArray<FRule>& Rules, const FKey& Key, const FString& Name)
    {
        int32 Kept = Rules.IndexOfByPredicate([&Key](const FRule& Each) { return TPolicy::IsAt(Each, Key); });
        if (Kept == INDEX_NONE)
        {
            Kept = Rules.Num();
            TPolicy::Init(Rules.AddDefaulted_GetRef(), Key, Name);
        }
        Rules[Kept].ReplacedBy.Reset();
        Rules[Kept].bEnabled = true;
        for (int32 Index = Rules.Num() - 1; Index > Kept; --Index)
        {
            if (TPolicy::IsAt(Rules[Index], Key)) Rules.RemoveAt(Index);
        }
        return true;
    }

    // Bot: Removes Key's rules, bringing FFX's own back.
    static bool Remove(TArray<FRule>& Rules, const FKey& Key)
    {
        return Rules.RemoveAll([&Key](const FRule& Each) { return TPolicy::IsAt(Each, Key); }) > 0;
    }
};

// Bot: Edits to rules that each list many keys (field effect rules their fp entries, battle effect rules their battle
// effects), with the same stand-in rules as TFFXOneKeyRuleEdits. A row's keys belong to one group of rules (a field
// effect's definition, a battle effect's every-model row). TPolicy gives FRule, FKey, FGroup, Keys(Rule),
// IsInGroup(Rule, Group) and Init(Rule, Group, Name). Rules left with no keys go.
template <typename TPolicy>
struct TFFXKeyListRuleEdits
{
    using FRule  = typename TPolicy::FRule;
    using FKey   = typename TPolicy::FKey;
    using FGroup = typename TPolicy::FGroup;

    // Bot: Adds Keys to Group's enabled rule spawning ReplacedBy, a new one named Name when there is none, taking them
    // out of rules that only hide.
    static bool AddStandIn(TArray<FRule>& Rules, const FGroup& Group, const TArray<FKey>& Keys, const FString& Name,
                           const TSoftClassPtr<AActor>& ReplacedBy)
    {
        const int32 RulesBefore = Rules.Num();
        int32 Joined = FindOrAddRule(Rules, Group, Name, ReplacedBy);
        bool bChanged = Rules.Num() != RulesBefore;
        bChanged |= TakeKeeping(Rules, Keys, &OnlyHides, &Joined);
        for (const FKey& Key : Keys)
        {
            TArray<FKey>& Listed = TPolicy::Keys(Rules[Joined]);
            if (Listed.Contains(Key)) continue;
            Listed.Add(Key);
            bChanged = true;
        }
        return bChanged;
    }

    // Bot: Takes Keys out of the rules spawning ReplacedBy; those they held that are then in no rule join Group's rule
    // that only hides (HideOnly), so FFX's effect stays hidden there.
    static bool RemoveStandIn(TArray<FRule>& Rules, const FGroup& Group, const TArray<FKey>& Keys, const FString& Name,
                              const TSoftClassPtr<AActor>& ReplacedBy)
    {
        const auto SpawnsIt = [&ReplacedBy](const FRule& Rule) { return Rule.ReplacedBy == ReplacedBy; };
        const TArray<FKey> Held = Keys.FilterByPredicate([&Rules, &SpawnsIt](const FKey& Key)
        {
            return Rules.ContainsByPredicate([&](const FRule& Rule) { return SpawnsIt(Rule) && TPolicy::Keys(Rule).Contains(Key); });
        });
        if (!TakeKeeping(Rules, Held, SpawnsIt, nullptr)) return false;

        const TArray<FKey> Unlisted = Held.FilterByPredicate([&Rules](const FKey& Key)
        {
            return !Rules.ContainsByPredicate([&Key](const FRule& Rule) { return TPolicy::Keys(Rule).Contains(Key); });
        });
        if (!Unlisted.IsEmpty()) HideOnly(Rules, Group, Unlisted, Name);
        return true;
    }

    // Bot: Moves Keys out of every rule into Group's enabled rule that only hides, a new one named Name when there is
    // none.
    static bool HideOnly(TArray<FRule>& Rules, const FGroup& Group, const TArray<FKey>& Keys, const FString& Name)
    {
        int32 Joined = FindOrAddRule(Rules, Group, Name, nullptr);
        TakeKeeping(Rules, Keys, &AnyRule, &Joined);
        TPolicy::Keys(Rules[Joined]).Append(Keys);
        return true;
    }

    // Bot: Takes Keys out of every rule, bringing FFX's own back.
    static bool Remove(TArray<FRule>& Rules, const TArray<FKey>& Keys)
    {
        return TakeKeeping(Rules, Keys, &AnyRule, nullptr);
    }

private:
    static bool OnlyHides(const FRule& Rule) { return Rule.ReplacedBy.IsNull(); }

    static bool AnyRule(const FRule&) { return true; }

    // Bot: Takes Keys out of the rules Which picks, dropping those left with no keys except the one at KeptIndex,
    // which KeptIndex keeps pointing at.
    template <typename TWhich>
    static bool TakeKeeping(TArray<FRule>& Rules, const TArray<FKey>& Keys, TWhich Which, int32* KeptIndex)
    {
        const TSet<FKey> Taken(Keys);
        bool bChanged = false;
        for (int32 Index = Rules.Num() - 1; Index >= 0; --Index)
        {
            FRule& Rule = Rules[Index];
            TArray<FKey>& Listed = TPolicy::Keys(Rule);
            if (!Which(Rule) || Listed.RemoveAll([&Taken](const FKey& Key) { return Taken.Contains(Key); }) == 0) continue;

            bChanged = true;
            if (!Listed.IsEmpty() || (KeptIndex && Index == *KeptIndex)) continue;
            Rules.RemoveAt(Index);
            if (KeptIndex && Index < *KeptIndex) --*KeptIndex;
        }
        return bChanged;
    }

    static int32 FindOrAddRule(TArray<FRule>& Rules, const FGroup& Group, const FString& Name, const TSoftClassPtr<AActor>& ReplacedBy)
    {
        const int32 Found = Rules.IndexOfByPredicate([&Group, &ReplacedBy](const FRule& Rule)
        {
            return Rule.bEnabled && TPolicy::IsInGroup(Rule, Group) && Rule.ReplacedBy == ReplacedBy;
        });
        if (Found != INDEX_NONE) return Found;

        FRule& Rule = Rules.AddDefaulted_GetRef();
        TPolicy::Init(Rule, Group, Name);
        Rule.ReplacedBy = ReplacedBy;
        return Rules.Num() - 1;
    }
};

#endif
