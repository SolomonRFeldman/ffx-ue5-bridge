#include "EffectCatalog/FFXBattleEffectRuleIndex.h"

#if WITH_EDITOR

#include "Engine/Engine.h"
#include "Replacement/FFXBattleEffectRules.h"
#include "Replacement/FFXReplacementSubsystem.h"

namespace
{
    UFFXReplacementSubsystem& Replacements() { return *GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>(); }

    TArray<FFFXBattleEffectRuleKey> ToRuleKeys(const TArray<int32>& Keys)
    {
        TArray<FFFXBattleEffectRuleKey> Effects;
        for (const int32 Key : Keys) Effects.Add(FFXBattleEffectKey::ToRuleKey(Key));
        return Effects;
    }

    FString StandInName(const FFFXBattleEffectRuleIndex::FRule& Rule)
    {
        if (!Rule.Niagara.IsNull() && !Rule.ReplacedBy.IsNull()) return TEXT("both Niagara and Replaced By: nothing spawns");
        if (!Rule.Niagara.IsNull()) return Rule.Niagara.GetAssetName();
        if (Rule.ReplacedBy.IsNull()) return TEXT("Hide only");

        FString Name = Rule.ReplacedBy.GetAssetName();
        Name.RemoveFromEnd(TEXT("_C"));
        return Name;
    }

    bool Spawns(const FFFXBattleEffectRuleIndex::FRule& Rule)
    {
        return Rule.bEnabled && (!Rule.Niagara.IsNull() || !Rule.ReplacedBy.IsNull());
    }
}

void FFFXBattleEffectRuleIndex::Update()
{
    if (Revision.IsSet() && *Revision == Replacements().GetRevision()) return;

    Revision = Replacements().GetRevision();
    Rules.Reset();
    RuleIndicesByKey.Reset();

    const UFFXReplacementMap* Map = Replacements().GetMap();
    if (!Map) return;

    for (const FFFXBattleEffectReplacement& Replacement : Map->BattleEffectReplacements)
    {
        FRule& Rule = Rules.Add_GetRef({ Replacement.Name, Replacement.Niagara, Replacement.ReplacedBy, Replacement.bEnabled });

        // Bot: UFFXReplacementSubsystem::Publish reports the effects no key can be made of.
        for (const FFFXBattleEffectRuleKey& Effect : Replacement.Effects)
        {
            int32 Key;
            if (!FFXBattleEffectKey::TryPack(Effect, Key) || Rule.Keys.Contains(Key)) continue;
            Rule.Keys.Add(Key);
            RuleIndicesByKey.FindOrAdd(Key).Add(Rules.Num() - 1);
        }
    }
}

TArray<const FFFXBattleEffectRuleIndex::FRule*> FFFXBattleEffectRuleIndex::Listing(TConstArrayView<int32> Keys) const
{
    TArray<int32> Indices;
    for (const int32 Key : Keys)
    {
        if (const TArray<int32>* AtKey = RuleIndicesByKey.Find(Key))
        {
            for (const int32 Index : *AtKey) Indices.AddUnique(Index);
        }
    }
    Indices.Sort();

    TArray<const FRule*> Listed;
    for (const int32 Index : Indices) Listed.Add(&Rules[Index]);
    return Listed;
}

FString FFFXBattleEffectRuleIndex::Describe(const TArray<FRule>& Rules)
{
    const TArray<FRule> Enabled = Rules.FilterByPredicate([](const FRule& Rule) { return Rule.bEnabled; });
    if (Enabled.IsEmpty()) return FString::Printf(TEXT("%s (off)"), *StandInName(Rules[0]));

    const TArray<FRule> Spawning = Enabled.FilterByPredicate(&Spawns);
    if (Spawning.IsEmpty()) return StandInName(Enabled[0]);

    TArray<FString> Names;
    for (const FRule& Rule : Spawning) Names.Add(StandInName(Rule));
    return FString::Join(Names, TEXT(" + "));
}

void FFFXBattleEffectRuleIndex::SetStandIn(const TArray<int32>& Keys, const FString& Name, const TSoftObjectPtr<UNiagaraSystem>& Niagara,
                                           const TSoftClassPtr<AActor>& ReplacedBy, bool bShown)
{
    if (bShown) Replacements().AddBattleEffectStandIn(ToRuleKeys(Keys), Name, Niagara, ReplacedBy);
    else        Replacements().RemoveBattleEffectStandIn(ToRuleKeys(Keys), Name, Niagara, ReplacedBy);
    Update();
}

void FFFXBattleEffectRuleIndex::HideOnly(const TArray<int32>& Keys, const FString& Name)
{
    Replacements().SetBattleEffects(ToRuleKeys(Keys), Name, nullptr, nullptr);
    Update();
}

void FFFXBattleEffectRuleIndex::Remove(const TArray<int32>& Keys)
{
    Replacements().RemoveBattleEffects(ToRuleKeys(Keys));
    Update();
}

#endif
