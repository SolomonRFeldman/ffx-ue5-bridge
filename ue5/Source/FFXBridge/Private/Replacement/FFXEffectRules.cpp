#include "Replacement/FFXEffectRules.h"

#include "Effects/FFXBattleEffectKey.h"
#include "StandIns/FFXStandInDiscovery.h"

namespace
{
    FFFXEffectRule RuleOf(const FFXStandInAsset& StandIn, int32 RuleIndex)
    {
        FFFXEffectRule Rule;
        Rule.StandIn    = StandIn.Class;
        Rule.ReplacedBy = StandIn.Spawned();
        Rule.bHides     = StandIn.Summary.Claims.Role == EFFXStandInRole::Replaces;
        Rule.RuleIndex  = RuleIndex;
        return Rule;
    }

    FString UnpackableProblem(const FFFXBattleEffectRuleKey& Effect)
    {
        if (Effect.UsesEffNo() && !FFXBattleEffectKey::IsEffNo(Effect.EffNo))
        {
            return FString::Printf(TEXT("Battle effect number %d is outside 0..%d; that effect is skipped."), Effect.EffNo, FFXBattleEffectKey::MaxEffNo);
        }
        return FString::Printf(TEXT("Battle effect model '%s' isn't a model path such as chr/mon/m117 or chr/wep/w007; that effect is skipped."), *Effect.Model);
    }
}

void FFXEffectRules::AddFieldEffects(TFFXEffectRules<FFFXFieldEffectEntry>& Rules, const FFXStandInAsset& StandIn, int32 RuleIndex)
{
    for (const FFFXFieldEffectEntry& Entry : StandIn.Summary.Claims.FieldEffectEntries) Rules.Add(Entry, RuleOf(StandIn, RuleIndex));
}

void FFXEffectRules::AddSpells(TFFXEffectRules<int32>& Rules, const FFXStandInAsset& StandIn, int32 RuleIndex)
{
    for (const int32 MagicId : StandIn.Summary.Claims.SpellMagicIds)
    {
        if (MagicId > 0) Rules.Add(MagicId, RuleOf(StandIn, RuleIndex));
    }
}

void FFXEffectRules::AddBattleEffects(TFFXEffectRules<int32>& Rules, const FFXStandInAsset& StandIn, int32 RuleIndex)
{
    for (const FFFXBattleEffectRuleKey& Effect : StandIn.Summary.Claims.BattleEffects)
    {
        int32 Key;
        if (FFXBattleEffectKey::TryPack(Effect, Key)) Rules.Add(Key, RuleOf(StandIn, RuleIndex));
    }
}

TArray<FString> FFXEffectRules::ProblemsOf(const FFFXStandInClaims& Claims)
{
    TArray<FString> Problems;
    for (const int32 MagicId : Claims.SpellMagicIds)
    {
        if (MagicId <= 0) Problems.Add(FString::Printf(TEXT("Spell magic id %d is below 1; it is skipped."), MagicId));
    }
    for (const FFFXBattleEffectRuleKey& Effect : Claims.BattleEffects)
    {
        int32 Key;
        if (!FFXBattleEffectKey::TryPack(Effect, Key)) Problems.Add(UnpackableProblem(Effect));
    }
    return Problems;
}
