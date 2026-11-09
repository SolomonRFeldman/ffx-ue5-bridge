#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NiagaraSystem.h"

// Bot: The FFX Effects tab's edits to effect rules that each list many keys, as battle effect rules list their battle
// effects. A row's keys belong to one group of rules (a battle effect's every-model row). TPolicy gives FRule, FKey,
// FGroup, Keys(Rule), IsInGroup(Rule, Group) and Init(Rule, Group, Name). Rules left with no keys go.
template <typename TPolicy>
struct TFFXEffectRuleEdits
{
    using FRule  = typename TPolicy::FRule;
    using FKey   = typename TPolicy::FKey;
    using FGroup = typename TPolicy::FGroup;

    // Bot: Moves Keys out of every rule into Group's enabled rule spawning Niagara or ReplacedBy (only hiding when both
    // are null), a new one named Name when there is none.
    static void Join(TArray<FRule>& Rules, const FGroup& Group, const TArray<FKey>& Keys, const FString& Name,
                     const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
    {
        int32 Joined = FindOrAddRule(Rules, Group, Name, Niagara, ReplacedBy);
        TakeKeeping(Rules, Keys, &AnyRule, &Joined);
        TPolicy::Keys(Rules[Joined]).Append(Keys);
    }

    // Bot: Adds Keys to Group's enabled rule spawning Niagara or ReplacedBy, a new one named Name when there is none,
    // taking them out of rules that only hide. Whether any rule changed.
    static bool AddStandIn(TArray<FRule>& Rules, const FGroup& Group, const TArray<FKey>& Keys, const FString& Name,
                           const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
    {
        const int32 RulesBefore = Rules.Num();
        int32 Joined = FindOrAddRule(Rules, Group, Name, Niagara, ReplacedBy);
        bool bChanged = Rules.Num() != RulesBefore;
        bChanged |= TakeKeeping(Rules, Keys, &HidesOnly, &Joined);
        for (const FKey& Key : Keys)
        {
            TArray<FKey>& Listed = TPolicy::Keys(Rules[Joined]);
            if (Listed.Contains(Key)) continue;
            Listed.Add(Key);
            bChanged = true;
        }
        return bChanged;
    }

    // Bot: Takes Keys out of the rules spawning Niagara or ReplacedBy; those they held that are then in no rule join
    // Group's rule that only hides (Join), so FFX's effect stays hidden there. Whether any rule changed.
    static bool RemoveStandIn(TArray<FRule>& Rules, const FGroup& Group, const TArray<FKey>& Keys, const FString& Name,
                              const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
    {
        const auto SpawnsIt = [&Niagara, &ReplacedBy](const FRule& Rule) { return Rule.Niagara == Niagara && Rule.ReplacedBy == ReplacedBy; };
        const TArray<FKey> Held = Keys.FilterByPredicate([&Rules, &SpawnsIt](const FKey& Key)
        {
            return Rules.ContainsByPredicate([&](const FRule& Rule) { return SpawnsIt(Rule) && TPolicy::Keys(Rule).Contains(Key); });
        });
        if (!TakeKeeping(Rules, Held, SpawnsIt, nullptr)) return false;

        const TArray<FKey> Unlisted = Held.FilterByPredicate([&Rules](const FKey& Key)
        {
            return !Rules.ContainsByPredicate([&Key](const FRule& Rule) { return TPolicy::Keys(Rule).Contains(Key); });
        });
        if (!Unlisted.IsEmpty()) Join(Rules, Group, Unlisted, Name, nullptr, nullptr);
        return true;
    }

    // Bot: Takes Keys out of every rule. Whether any rule changed.
    static bool Take(TArray<FRule>& Rules, const TArray<FKey>& Keys)
    {
        return TakeKeeping(Rules, Keys, &AnyRule, nullptr);
    }

private:
    static bool HidesOnly(const FRule& Rule) { return Rule.Niagara.IsNull() && Rule.ReplacedBy.IsNull(); }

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

    static int32 FindOrAddRule(TArray<FRule>& Rules, const FGroup& Group, const FString& Name,
                               const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
    {
        const int32 Found = Rules.IndexOfByPredicate([&Group, &Niagara, &ReplacedBy](const FRule& Rule)
        {
            return Rule.bEnabled && TPolicy::IsInGroup(Rule, Group) && Rule.Niagara == Niagara && Rule.ReplacedBy == ReplacedBy;
        });
        if (Found != INDEX_NONE) return Found;

        FRule& Rule = Rules.AddDefaulted_GetRef();
        TPolicy::Init(Rule, Group, Name);
        Rule.Niagara = Niagara;
        Rule.ReplacedBy = ReplacedBy;
        return Rules.Num() - 1;
    }
};
