#include "Effects/FFXBattleEffectKey.h"

#include "Replacement/FFXReplacementKeys.h"

bool FFXBattleEffectKey::TryPack(const FFFXBattleEffectRuleKey& Key, int32& OutKey)
{
    if (Key.UsesEffNo() && !IsEffNo(Key.EffNo)) return false;
    if (!Key.NamesModel())
    {
        OutKey = Pack(BattleCommon, EFFXBattleEffectRole::Number, Key.EffNo);
        return true;
    }

    uint16 ModelId;
    if (!FFXModelPath::ToModelId(Key.Model, ModelId)) return false;
    OutKey = Pack(ModelId, Key.Effect, Key.Effect == EFFXBattleEffectRole::Number ? Key.EffNo : 0);
    return true;
}

FFFXBattleEffectRuleKey FFXBattleEffectKey::ToRuleKey(int32 Key)
{
    const uint16 Source = SourceOf(Key);
    FFFXBattleEffectRuleKey RuleKey;
    RuleKey.Source = Source == BattleCommon ? EFFXBattleEffectSource::BattleCommon : EFFXBattleEffectSource::OneModel;
    if (RuleKey.NamesModel()) RuleKey.Model = FFXModelPath::Describe(Source);
    RuleKey.Effect = RoleOf(Key);
    RuleKey.EffNo  = EffNoOf(Key);
    return RuleKey;
}
