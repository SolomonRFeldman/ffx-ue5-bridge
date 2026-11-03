#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectKey.h"
#include "Replacement/FFXReplacementMap.h"

namespace FFXBattleEffectKey
{
    // Bot: Key's packed rule key, as TryRuleKey makes it.
    inline bool TryPack(const FFFXBattleEffectRuleKey& Key, int32& OutKey) { return TryRuleKey(Key.Source, Key.Model, Key.Effect, Key.EffNo, OutKey); }
}

// Bot: The enabled battle effect rules listing each packed rule key, in map order; each spawns its own stand-in on an
// effect it covers. Problems names the effects no rule key can be made of.
struct FFXBRIDGE_API FFFXBattleEffectRules
{
    TMap<int32, TArray<const FFFXBattleEffectReplacement*>> RulesByKey;
    TArray<FString> Problems;

    static FFFXBattleEffectRules Of(const UFFXReplacementMap& Map);
};
