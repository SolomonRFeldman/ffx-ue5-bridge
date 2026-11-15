#include "Replacement/FFXRuleEdits.h"

#if WITH_EDITOR

#include "Effects/FFXBattleEffectKey.h"
#include "Replacement/FFXFieldEffectDefinition.h"
#include "Replacement/FFXRuleEditTemplates.h"

namespace
{
    struct FActorRulePolicy
    {
        using FRule = FFFXActorReplacement;
        using FKey  = FString;

        static bool IsAt(const FRule& Rule, const FString& Model) { return Rule.Model == Model; }
        static void Init(FRule& Rule, const FString& Model, const FString&) { Rule.Model = Model; }
    };

    struct FSpellRulePolicy
    {
        using FRule = FFFXSpellReplacement;
        using FKey  = int32;

        static bool IsAt(const FRule& Rule, int32 MagicId) { return Rule.MagicId == MagicId; }

        static void Init(FRule& Rule, int32 MagicId, const FString& Name)
        {
            Rule.MagicId = MagicId;
            Rule.Name = Name;
        }
    };

    struct FFieldEffectRulePolicy
    {
        using FRule  = FFFXFieldEffectReplacement;
        using FKey   = FFFXFieldEffectEntry;
        using FGroup = uint64;

        static TArray<FKey>& Keys(FRule& Rule) { return Rule.Entries; }
        static const TArray<FKey>& Keys(const FRule& Rule) { return Rule.Entries; }

        static bool IsInGroup(const FRule& Rule, uint64 Definition)
        {
            uint64 RuleDefinition;
            return FFXFieldEffectDefinition::TryParse(Rule.Definition, RuleDefinition) && RuleDefinition == Definition;
        }

        static void Init(FRule& Rule, uint64 Definition, const FString& Name)
        {
            Rule.Definition = FFXFieldEffectDefinition::ToText(Definition);
            Rule.Name = Name;
        }
    };

    int32 RowOf(const FFFXBattleEffectRuleKey& Effect)
    {
        int32 Key;
        return FFXBattleEffectKey::TryPack(Effect, Key) ? FFXBattleEffectKey::EveryModelRowOf(Key) : INDEX_NONE;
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
            return Rule.Effects.ContainsByPredicate([Row](const FKey& Effect) { return RowOf(Effect) == Row; });
        }

        static void Init(FRule& Rule, int32, const FString& Name) { Rule.Name = Name; }
    };

    using FActorEdits       = TFFXOneKeyRuleEdits<FActorRulePolicy>;
    using FSpellEdits       = TFFXOneKeyRuleEdits<FSpellRulePolicy>;
    using FFieldEffectEdits = TFFXKeyListRuleEdits<FFieldEffectRulePolicy>;
    using FBattleEffectEdits = TFFXKeyListRuleEdits<FBattleEffectRulePolicy>;

    TArray<FFFXBattleEffectRuleKey> RuleKeysOf(const TArray<int32>& Keys)
    {
        TArray<FFFXBattleEffectRuleKey> Effects;
        for (const int32 Key : Keys) Effects.Add(FFXBattleEffectKey::ToRuleKey(Key));
        return Effects;
    }

    int32 RowOf(const TArray<int32>& Keys) { return Keys.IsEmpty() ? INDEX_NONE : FFXBattleEffectKey::EveryModelRowOf(Keys[0]); }
}

bool FFXActorRuleEdits::SetEnabled(UFFXReplacementMap& Map, const FString& Model, bool bEnabled)
{
    bool bChanged = false;
    for (FFFXActorReplacement& Rule : Map.ActorReplacements)
    {
        if (Rule.Model != Model || Rule.bEnabled == bEnabled) continue;
        Rule.bEnabled = bEnabled;
        bChanged = true;
    }
    if (bEnabled && !Map.ActorReplacements.ContainsByPredicate([&Model](const FFFXActorReplacement& Rule) { return Rule.Model == Model; }))
    {
        Map.ActorReplacements.AddDefaulted_GetRef().Model = Model;
        bChanged = true;
    }
    return bChanged;
}

bool FFXActorRuleEdits::AddStandIn(UFFXReplacementMap& Map, const FString& Model, const TSoftClassPtr<AActor>& ReplacedBy)
{
    const TArray<FFFXActorReplacement>& Rules = Map.ActorReplacements;
    const bool bAnyOfModel = Rules.ContainsByPredicate([&Model](const FFFXActorReplacement& Rule) { return Rule.Model == Model; });
    const bool bAnyEnabled = Rules.ContainsByPredicate([&Model](const FFFXActorReplacement& Rule) { return Rule.Model == Model && Rule.bEnabled; });
    return FActorEdits::AddStandIn(Map.ActorReplacements, Model, FString(), ReplacedBy, !bAnyOfModel || bAnyEnabled);
}

bool FFXActorRuleEdits::RemoveStandIn(UFFXReplacementMap& Map, const FString& Model, const TSoftClassPtr<AActor>& ReplacedBy)
{
    return FActorEdits::RemoveStandIn(Map.ActorReplacements, Model, ReplacedBy);
}

bool FFXSpellRuleEdits::AddStandIn(UFFXReplacementMap& Map, int32 MagicId, const FString& Name, const TSoftClassPtr<AActor>& ReplacedBy)
{
    return FSpellEdits::AddStandIn(Map.SpellReplacements, MagicId, Name, ReplacedBy, true);
}

bool FFXSpellRuleEdits::RemoveStandIn(UFFXReplacementMap& Map, int32 MagicId, const TSoftClassPtr<AActor>& ReplacedBy)
{
    return FSpellEdits::RemoveStandIn(Map.SpellReplacements, MagicId, ReplacedBy);
}

bool FFXSpellRuleEdits::HideOnly(UFFXReplacementMap& Map, int32 MagicId, const FString& Name)
{
    return FSpellEdits::HideOnly(Map.SpellReplacements, MagicId, Name);
}

bool FFXSpellRuleEdits::Remove(UFFXReplacementMap& Map, int32 MagicId)
{
    return FSpellEdits::Remove(Map.SpellReplacements, MagicId);
}

bool FFXFieldEffectRuleEdits::AddStandIn(UFFXReplacementMap& Map, uint64 Definition, const TArray<FFFXFieldEffectEntry>& Entries, const FString& Name,
                                         const TSoftClassPtr<AActor>& ReplacedBy)
{
    return FFieldEffectEdits::AddStandIn(Map.FieldEffectReplacements, Definition, Entries, Name, ReplacedBy);
}

bool FFXFieldEffectRuleEdits::RemoveStandIn(UFFXReplacementMap& Map, uint64 Definition, const TArray<FFFXFieldEffectEntry>& Entries, const FString& Name,
                                            const TSoftClassPtr<AActor>& ReplacedBy)
{
    return FFieldEffectEdits::RemoveStandIn(Map.FieldEffectReplacements, Definition, Entries, Name, ReplacedBy);
}

bool FFXFieldEffectRuleEdits::HideOnly(UFFXReplacementMap& Map, uint64 Definition, const TArray<FFFXFieldEffectEntry>& Entries, const FString& Name)
{
    return FFieldEffectEdits::HideOnly(Map.FieldEffectReplacements, Definition, Entries, Name);
}

bool FFXFieldEffectRuleEdits::Remove(UFFXReplacementMap& Map, const TArray<FFFXFieldEffectEntry>& Entries)
{
    return FFieldEffectEdits::Remove(Map.FieldEffectReplacements, Entries);
}

bool FFXBattleEffectRuleEdits::AddStandIn(UFFXReplacementMap& Map, const TArray<int32>& Keys, const FString& Name, const TSoftClassPtr<AActor>& ReplacedBy)
{
    return FBattleEffectEdits::AddStandIn(Map.BattleEffectReplacements, RowOf(Keys), RuleKeysOf(Keys), Name, ReplacedBy);
}

bool FFXBattleEffectRuleEdits::RemoveStandIn(UFFXReplacementMap& Map, const TArray<int32>& Keys, const FString& Name, const TSoftClassPtr<AActor>& ReplacedBy)
{
    return FBattleEffectEdits::RemoveStandIn(Map.BattleEffectReplacements, RowOf(Keys), RuleKeysOf(Keys), Name, ReplacedBy);
}

bool FFXBattleEffectRuleEdits::HideOnly(UFFXReplacementMap& Map, const TArray<int32>& Keys, const FString& Name)
{
    return FBattleEffectEdits::HideOnly(Map.BattleEffectReplacements, RowOf(Keys), RuleKeysOf(Keys), Name);
}

bool FFXBattleEffectRuleEdits::Remove(UFFXReplacementMap& Map, const TArray<int32>& Keys)
{
    return FBattleEffectEdits::Remove(Map.BattleEffectReplacements, RuleKeysOf(Keys));
}

#endif
