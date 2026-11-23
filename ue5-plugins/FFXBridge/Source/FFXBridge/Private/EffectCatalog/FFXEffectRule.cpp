#include "EffectCatalog/FFXEffectRule.h"

#if WITH_EDITOR

#include "CharacterSource/FFXReplacedByMenu.h"

FString FFXEffectRule::Describe(const TArray<FFFXEffectRule>& Rules)
{
    TArray<TSoftClassPtr<AActor>> Classes;
    for (const FFFXEffectRule& Rule : Rules) Classes.Add(Rule.StandIn);
    return FFXReplacedByMenu::JoinNames(Classes);
}

FString FFXEffectRule::DescribeAcross(const TArray<TPair<FFFXEffectRule, int32>>& RulesHeld, int32 Listed, int32 Total, const TCHAR* One, const TCHAR* Many)
{
    const auto Count = [One, Many](int32 Keys) { return FString::Printf(TEXT("%d %s"), Keys, Keys == 1 ? One : Many); };
    if (!RulesHeld.ContainsByPredicate([Total](const TPair<FFFXEffectRule, int32>& Rule) { return Rule.Value < Total; }))
    {
        TArray<FFFXEffectRule> Rules;
        for (const TPair<FFFXEffectRule, int32>& Rule : RulesHeld) Rules.Add(Rule.Key);
        return Describe(Rules);
    }

    TArray<FString> Parts;
    for (const TPair<FFFXEffectRule, int32>& Rule : RulesHeld) Parts.Add(FString::Printf(TEXT("%s at %s"), *Describe({ Rule.Key }), *Count(Rule.Value)));
    if (Listed < Total) Parts.Add(FString::Printf(TEXT("FFX's at %s"), *Count(Total - Listed)));
    return FString::Join(Parts, TEXT(" · "));
}

#endif
