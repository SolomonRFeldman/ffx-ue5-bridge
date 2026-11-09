#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXModelPath.h"
#include "Effects/FFXBattleEffectRole.h"

// Bot: Battle effect identities and rule keys, packed as the mod's BattleEffectKey packs them:
// Source << 16 | Role << 12 | EffNo (12 bits). Source is the model whose own effect data it comes from (a party
// member's weapon) or BattleCommon; a role key's EffNo is 0.
namespace FFXBattleEffectKey
{
    inline constexpr uint16 BattleCommon = 0xFFFF;
    inline constexpr int32  MaxRuleKeys  = 2;
    inline constexpr int32  MaxEffNo     = 0xFFF;

    // Bot: The source of the FFX Effects tab's rows that set a role or number on every model at once. Only the tab and
    // its edits use it: no rule key or effect has it.
    inline constexpr uint16 EveryModelRow = 0xFFFE;

    using FRuleKeys = TArray<int32, TInlineAllocator<MaxRuleKeys>>;

    inline bool IsEffNo(int32 EffNo) { return EffNo >= 0 && EffNo <= MaxEffNo; }

    inline int32 Pack(uint16 Source, EFFXBattleEffectRole Role, int32 EffNo)
    {
        return static_cast<int32>(static_cast<uint32>(Source) << 16 | static_cast<uint32>(Role) << 12 | static_cast<uint32>(EffNo & 0xFFF));
    }

    // Bot: The rule keys that cover an effect: its number on its source, then its role on its source when it has one.
    // The mod's BattleEffectKey.RuleKeys lists the same.
    inline FRuleKeys RuleKeysOf(uint16 Source, EFFXBattleEffectRole Role, int32 EffNo)
    {
        FRuleKeys Keys;
        Keys.Add(Pack(Source, EFFXBattleEffectRole::Number, EffNo));
        if (Source != BattleCommon && Role != EFFXBattleEffectRole::Number) Keys.Add(Pack(Source, Role, 0));
        return Keys;
    }

    inline uint16 SourceOf(int32 Key) { return static_cast<uint16>(static_cast<uint32>(Key) >> 16); }
    inline EFFXBattleEffectRole RoleOf(int32 Key) { return static_cast<EFFXBattleEffectRole>(Key >> 12 & 0xF); }
    inline int32 EffNoOf(int32 Key) { return Key & 0xFFF; }

    // Bot: The tab's row setting Key on every model at once; a battle common key is its own row.
    inline int32 EveryModelRowOf(int32 Key)
    {
        return SourceOf(Key) == BattleCommon ? Key : Pack(EveryModelRow, RoleOf(Key), EffNoOf(Key));
    }

    inline bool UsesEffNo(EFFXBattleEffectSource Scope, EFFXBattleEffectRole Effect)
    {
        return Scope == EFFXBattleEffectSource::BattleCommon || Effect == EFFXBattleEffectRole::Number;
    }

    // Bot: A rule's key; false when it names one model and Model is not a model path such as chr/mon/m117, or when
    // its EffNo is outside the 12 bits a key holds.
    inline bool TryRuleKey(EFFXBattleEffectSource Scope, const FString& Model, EFFXBattleEffectRole Effect, int32 EffNo, int32& OutKey)
    {
        if (UsesEffNo(Scope, Effect) && !IsEffNo(EffNo)) return false;

        switch (Scope)
        {
            case EFFXBattleEffectSource::BattleCommon:
                OutKey = Pack(BattleCommon, EFFXBattleEffectRole::Number, EffNo);
                return true;
            default:
            {
                uint16 ModelId;
                if (!FFXModelPath::ToModelId(Model, ModelId)) return false;
                OutKey = Pack(ModelId, Effect, Effect == EFFXBattleEffectRole::Number ? EffNo : 0);
                return true;
            }
        }
    }

    // Bot: The rule fields that make Key, as TryRuleKey reads them.
    inline void ToRule(int32 Key, EFFXBattleEffectSource& OutScope, FString& OutModel, EFFXBattleEffectRole& OutEffect, int32& OutEffNo)
    {
        const uint16 Source = SourceOf(Key);
        OutScope  = Source == BattleCommon ? EFFXBattleEffectSource::BattleCommon : EFFXBattleEffectSource::OneModel;
        OutModel  = OutScope == EFFXBattleEffectSource::OneModel ? FFXModelPath::Describe(Source) : FString();
        OutEffect = RoleOf(Key);
        OutEffNo  = EffNoOf(Key);
    }

    inline FString DescribeSource(uint16 Source)
    {
        if (Source == BattleCommon) return TEXT("battle common");
        if (Source == EveryModelRow) return TEXT("every model");
        return FFXModelPath::Describe(Source);
    }

    inline FString DescribeRole(EFFXBattleEffectRole Role)
    {
        return UEnum::GetDisplayValueAsText(Role).ToString().ToLower();
    }

    // Bot: e.g. "chr/wep/w007 effNo 8 (hit)" or "battle common effNo 63".
    inline FString Describe(uint16 Source, EFFXBattleEffectRole Role, int32 EffNo)
    {
        const FString Number = FString::Printf(TEXT("%s effNo %d"), *DescribeSource(Source), EffNo);
        return Role == EFFXBattleEffectRole::Number ? Number : FString::Printf(TEXT("%s (%s)"), *Number, *DescribeRole(Role));
    }

    // Bot: e.g. "every model's trail" or "chr/mon/m117 effNo 12".
    inline FString DescribeRuleKey(int32 Key)
    {
        const uint16 Source = SourceOf(Key);
        const EFFXBattleEffectRole Role = RoleOf(Key);
        if (Role == EFFXBattleEffectRole::Number) return FString::Printf(TEXT("%s effNo %d"), *DescribeSource(Source), EffNoOf(Key));
        return FString::Printf(TEXT("%s's %s"), *DescribeSource(Source), *DescribeRole(Role));
    }
}
