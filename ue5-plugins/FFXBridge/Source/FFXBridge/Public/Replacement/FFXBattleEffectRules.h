#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectKey.h"
#include "Replacement/FFXReplacementMap.h"

namespace FFXBattleEffectKey
{
    // Bot: Key's packed rule key, as TryRuleKey makes it.
    inline bool TryPack(const FFFXBattleEffectRuleKey& Key, int32& OutKey) { return TryRuleKey(Key.Source, Key.Model, Key.Effect, Key.EffNo, OutKey); }

    inline FFFXBattleEffectRuleKey ToRuleKey(int32 Key)
    {
        FFFXBattleEffectRuleKey Out;
        ToRule(Key, Out.Source, Out.Model, Out.Effect, Out.EffNo);
        return Out;
    }
}

// Bot: The enabled battle effect rules listing each packed rule key, in map order; each spawns its own stand-in on an
// effect it covers. Problems names the effects no rule key can be made of.
struct FFXBRIDGE_API FFFXBattleEffectRules
{
    TMap<int32, TArray<const FFFXBattleEffectReplacement*>> RulesByKey;
    TArray<FString> Problems;

    static FFFXBattleEffectRules Of(const UFFXReplacementMap& Map);
};

// Bot: The FFX Effects tab's edits to a map's battle effect rules, as TFFXEffectRuleEdits makes them, the rules of one
// every-model row (FFXBattleEffectKey::EveryModelRowOf) being one group. Effects all belong to that one row.
namespace FFXBattleEffectRuleEdits
{
    FFXBRIDGE_API void Join(TArray<FFFXBattleEffectReplacement>& Rules, const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                            const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy);
    FFXBRIDGE_API bool AddStandIn(TArray<FFFXBattleEffectReplacement>& Rules, const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                                  const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy);
    FFXBRIDGE_API bool RemoveStandIn(TArray<FFFXBattleEffectReplacement>& Rules, const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                                     const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy);
    FFXBRIDGE_API bool Take(TArray<FFFXBattleEffectReplacement>& Rules, const TArray<FFFXBattleEffectRuleKey>& Effects);
}
