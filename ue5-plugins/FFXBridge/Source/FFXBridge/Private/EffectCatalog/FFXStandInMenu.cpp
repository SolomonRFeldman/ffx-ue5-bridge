#include "EffectCatalog/FFXStandInMenu.h"

#if WITH_EDITOR

#include "CharacterSource/FFXReplacedByMenu.h"
#include "EffectCatalog/FFXEffectRule.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"

namespace
{
    const uint32 StandInMenuMaxHeight = 500;

    bool StandsIn(const IFFXStandInTarget& Target, const TSoftClassPtr<AActor>& Class)
    {
        return Target.OwnRules().ContainsByPredicate([&](const FFFXEffectRule& Rule) { return Rule.StandIn == Class; });
    }
}

TSharedRef<SWidget> FFXStandInMenu::Make(TSharedRef<IFFXStandInTarget> Target)
{
    FMenuBuilder Menu(/*bInShouldCloseWindowAfterMenuSelection*/ false, nullptr);

    TArray<TSoftClassPtr<AActor>> Picked;
    for (const FFFXEffectRule& Rule : Target->OwnRules()) Picked.AddUnique(Rule.StandIn);

    FFXReplacedByMenu::AddChecklist(Menu, Picked,
                                    [Target](const TSoftClassPtr<AActor>& Class) { return StandsIn(*Target, Class); },
                                    [Target](const TSoftClassPtr<AActor>& Class, bool bTicked) { Target->SetStandIn(Class, bTicked); });

    return Menu.MakeWidget(nullptr, StandInMenuMaxHeight);
}

#endif
