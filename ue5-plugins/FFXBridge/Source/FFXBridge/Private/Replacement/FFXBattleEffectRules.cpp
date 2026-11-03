#include "Replacement/FFXBattleEffectRules.h"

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
