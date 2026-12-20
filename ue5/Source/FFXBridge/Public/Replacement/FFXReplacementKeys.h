#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectRole.h"
#include "FFXReplacementKeys.generated.h"

// One fp entry of one room: FFX's own identity for a field effect it runs.
USTRUCT(BlueprintType)
struct FFFXFieldEffectEntry
{
    GENERATED_BODY()

    // e.g. "map/bsil/bsil05".
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    FString LevelName;

    // The entry's index in the room's fp table, as FFX Proxies labels its marker ("fx 48").
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    int32 Entry = 0;

    bool operator==(const FFFXFieldEffectEntry& Other) const { return Entry == Other.Entry && LevelName == Other.LevelName; }
};

inline uint32 GetTypeHash(const FFFXFieldEffectEntry& Key)
{
    return HashCombine(GetTypeHash(Key.LevelName), ::GetTypeHash(Key.Entry));
}

// One battle effect, as FFX names it: a model's number or role, or a battle common number.
USTRUCT(BlueprintType)
struct FFFXBattleEffectRuleKey
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    EFFXBattleEffectSource Source = EFFXBattleEffectSource::OneModel;

    // A model path such as chr/mon/m117; a party member's effects are their weapon's, such as chr/wep/w007.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX", meta = (EditCondition = "Source == EFFXBattleEffectSource::OneModel", EditConditionHides))
    FString Model;

    // Which of its effects: a role, whatever number FFX plays it as, or one number. Battle common has only numbers.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX", meta = (EditCondition = "Source != EFFXBattleEffectSource::BattleCommon", EditConditionHides))
    EFFXBattleEffectRole Effect = EFFXBattleEffectRole::Number;

    // The effect's number in its file; ffx.BattleEffects.Log names the ones playing.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX", meta = (EditCondition = "Source == EFFXBattleEffectSource::BattleCommon || Effect == EFFXBattleEffectRole::Number", EditConditionHides, ClampMin = "0", ClampMax = "4095"))
    int32 EffNo = 0;

    bool NamesModel() const { return Source == EFFXBattleEffectSource::OneModel; }
    bool UsesEffNo() const { return !NamesModel() || Effect == EFFXBattleEffectRole::Number; }

    // Bot: Equal when they name the same effect, whatever the fields the key does not use hold.
    bool operator==(const FFFXBattleEffectRuleKey& Other) const
    {
        return Source == Other.Source && (!NamesModel() || (Model == Other.Model && Effect == Other.Effect))
            && (!UsesEffNo() || EffNo == Other.EffNo);
    }
};

inline uint32 GetTypeHash(const FFFXBattleEffectRuleKey& Key)
{
    uint32 Hash = ::GetTypeHash(Key.Source);
    if (Key.NamesModel()) Hash = HashCombine(Hash, HashCombine(GetTypeHash(Key.Model), ::GetTypeHash(Key.Effect)));
    return Key.UsesEffNo() ? HashCombine(Hash, ::GetTypeHash(Key.EffNo)) : Hash;
}
