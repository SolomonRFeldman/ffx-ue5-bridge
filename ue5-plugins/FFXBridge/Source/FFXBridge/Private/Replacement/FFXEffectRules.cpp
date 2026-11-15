#include "Replacement/FFXEffectRules.h"

#include "Effects/FFXBattleEffectKey.h"

namespace
{
    template <typename TReplacement>
    FFFXEffectRule RuleOf(const TReplacement& Replacement, int32 RuleIndex)
    {
        FFFXEffectRule Rule;
        Rule.Name       = Replacement.Name;
        Rule.ReplacedBy = Replacement.ReplacedBy;
        Rule.bEnabled   = Replacement.bEnabled;
        Rule.RuleIndex  = RuleIndex;
        return Rule;
    }

    FString UnpackableProblem(const FFFXBattleEffectReplacement& Rule, const FFFXBattleEffectRuleKey& Effect)
    {
        if (Effect.UsesEffNo() && !FFXBattleEffectKey::IsEffNo(Effect.EffNo))
        {
            return FString::Printf(TEXT("battle effect replacement '%s' lists effect number %d, outside 0..%d; that effect is skipped."),
                                   *Rule.Name, Effect.EffNo, FFXBattleEffectKey::MaxEffNo);
        }
        return FString::Printf(TEXT("battle effect replacement '%s' lists model '%s', not a model path such as chr/mon/m117 or chr/wep/w007; that effect is skipped."),
                               *Rule.Name, *Effect.Model);
    }
}

TFFXEffectRules<FFFXFieldEffectEntry> FFXEffectRules::FieldEffects(const UFFXReplacementMap& Map)
{
    TFFXEffectRules<FFFXFieldEffectEntry> Rules;
    for (int32 RuleIndex = 0; RuleIndex < Map.FieldEffectReplacements.Num(); ++RuleIndex)
    {
        const FFFXFieldEffectReplacement& Replacement = Map.FieldEffectReplacements[RuleIndex];
        if (Replacement.bEnabled && Replacement.Entries.IsEmpty())
        {
            Rules.Problems.Add(FString::Printf(TEXT("field effect replacement '%s' (%s) lists no entries, so it replaces nothing; set it again in the FFX Effects tab."),
                                               *Replacement.Name, *Replacement.Definition));
        }
        for (const FFFXFieldEffectEntry& Entry : Replacement.Entries) Rules.Add(Entry, RuleOf(Replacement, RuleIndex));
    }
    return Rules;
}

TFFXEffectRules<int32> FFXEffectRules::Spells(const UFFXReplacementMap& Map)
{
    TFFXEffectRules<int32> Rules;
    for (int32 RuleIndex = 0; RuleIndex < Map.SpellReplacements.Num(); ++RuleIndex)
    {
        const FFFXSpellReplacement& Replacement = Map.SpellReplacements[RuleIndex];
        if (Replacement.MagicId > 0)
        {
            Rules.Add(Replacement.MagicId, RuleOf(Replacement, RuleIndex));
            continue;
        }
        if (Replacement.bEnabled) Rules.Problems.Add(FString::Printf(TEXT("spell replacement '%s' has no magic id; skipped."), *Replacement.Name));
    }
    return Rules;
}

TFFXEffectRules<int32> FFXEffectRules::BattleEffects(const UFFXReplacementMap& Map)
{
    TFFXEffectRules<int32> Rules;
    for (int32 RuleIndex = 0; RuleIndex < Map.BattleEffectReplacements.Num(); ++RuleIndex)
    {
        const FFFXBattleEffectReplacement& Replacement = Map.BattleEffectReplacements[RuleIndex];
        if (Replacement.bEnabled && Replacement.Effects.IsEmpty())
        {
            Rules.Problems.Add(FString::Printf(TEXT("battle effect replacement '%s' lists no effects, so it replaces nothing."), *Replacement.Name));
        }
        for (const FFFXBattleEffectRuleKey& Effect : Replacement.Effects)
        {
            int32 Key;
            if (FFXBattleEffectKey::TryPack(Effect, Key))
            {
                Rules.Add(Key, RuleOf(Replacement, RuleIndex));
                continue;
            }
            if (Replacement.bEnabled) Rules.Problems.Add(UnpackableProblem(Replacement, Effect));
        }
    }
    return Rules;
}
