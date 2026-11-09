#include "Replacement/FFXBattleEffectRules.h"

#include "Replacement/FFXEffectRuleEdits.h"

namespace
{
    int32 RowOf(const FFFXBattleEffectRuleKey& Key)
    {
        int32 Packed;
        return FFXBattleEffectKey::TryPack(Key, Packed) ? FFXBattleEffectKey::EveryModelRowOf(Packed) : INDEX_NONE;
    }

    struct FBattleEffectRulePolicy
    {
        using FRule  = FFFXBattleEffectReplacement;
        using FKey   = FFFXBattleEffectRuleKey;
        using FGroup = int32;

        static TArray<FKey>& Keys(FRule& Rule) { return Rule.Effects; }
        static const TArray<FKey>& Keys(const FRule& Rule) { return Rule.Effects; }

        static bool IsInGroup(const FRule& Rule, int32 Row)
        {
            return Rule.Effects.ContainsByPredicate([Row](const FKey& Key) { return RowOf(Key) == Row; });
        }

        static void Init(FRule& Rule, int32, const FString& Name) { Rule.Name = Name; }
    };

    using FEdits = TFFXEffectRuleEdits<FBattleEffectRulePolicy>;

    int32 RowOf(const TArray<FFFXBattleEffectRuleKey>& Effects) { return Effects.IsEmpty() ? INDEX_NONE : RowOf(Effects[0]); }
}

FFFXBattleEffectRules FFFXBattleEffectRules::Of(const UFFXReplacementMap& Map)
{
    FFFXBattleEffectRules Rules;
    for (const FFFXBattleEffectReplacement& Rule : Map.BattleEffectReplacements)
    {
        if (!Rule.bEnabled) continue;

        if (Rule.Effects.IsEmpty())
        {
            Rules.Problems.Add(FString::Printf(TEXT("battle effect replacement '%s' lists no effects, so it replaces nothing."), *Rule.Name));
            continue;
        }
        for (const FFFXBattleEffectRuleKey& Effect : Rule.Effects)
        {
            int32 Key;
            if (FFXBattleEffectKey::TryPack(Effect, Key))
            {
                Rules.RulesByKey.FindOrAdd(Key).AddUnique(&Rule);
                continue;
            }
            Rules.Problems.Add(Effect.UsesEffNo() && !FFXBattleEffectKey::IsEffNo(Effect.EffNo)
                ? FString::Printf(TEXT("battle effect replacement '%s' lists effect number %d, outside 0..%d; that effect is skipped."),
                                  *Rule.Name, Effect.EffNo, FFXBattleEffectKey::MaxEffNo)
                : FString::Printf(TEXT("battle effect replacement '%s' lists model '%s', not a model path such as chr/mon/m117 or chr/wep/w007; that effect is skipped."),
                                  *Rule.Name, *Effect.Model));
        }
    }
    return Rules;
}

void FFXBattleEffectRuleEdits::Join(TArray<FFFXBattleEffectReplacement>& Rules, const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                                    const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
{
    FEdits::Join(Rules, RowOf(Effects), Effects, Name, Niagara, ReplacedBy);
}

bool FFXBattleEffectRuleEdits::AddStandIn(TArray<FFFXBattleEffectReplacement>& Rules, const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                                          const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
{
    return FEdits::AddStandIn(Rules, RowOf(Effects), Effects, Name, Niagara, ReplacedBy);
}

bool FFXBattleEffectRuleEdits::RemoveStandIn(TArray<FFFXBattleEffectReplacement>& Rules, const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                                             const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
{
    return FEdits::RemoveStandIn(Rules, RowOf(Effects), Effects, Name, Niagara, ReplacedBy);
}

bool FFXBattleEffectRuleEdits::Take(TArray<FFFXBattleEffectReplacement>& Rules, const TArray<FFFXBattleEffectRuleKey>& Effects)
{
    return FEdits::Take(Rules, Effects);
}
