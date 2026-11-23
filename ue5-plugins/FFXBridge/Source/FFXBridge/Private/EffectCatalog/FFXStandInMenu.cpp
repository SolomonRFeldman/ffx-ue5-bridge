#include "EffectCatalog/FFXStandInMenu.h"

#if WITH_EDITOR

#include "CharacterSource/FFXReplacedByMenu.h"
#include "EffectCatalog/FFXEffectRule.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"

namespace
{
    const uint32 StandInMenuMaxHeight = 500;

    bool Spawns(const IFFXStandInTarget& Target, const TSoftClassPtr<AActor>& ReplacedBy)
    {
        return Target.OwnRules().ContainsByPredicate([&](const FFFXEffectRule& Rule) { return Rule.Spawns() && Rule.ReplacedBy == ReplacedBy; });
    }

    bool OnlyHides(const IFFXStandInTarget& Target)
    {
        const TArray<FFFXEffectRule> Rules = Target.OwnRules();
        return Rules.ContainsByPredicate([](const FFFXEffectRule& Rule) { return Rule.bEnabled && !Rule.SpawnsAnything(); })
            && !Rules.ContainsByPredicate([](const FFFXEffectRule& Rule) { return Rule.Spawns(); });
    }

    void AddChoice(FMenuBuilder& Menu, const FText& Label, const FText& Tooltip, TFunction<void()> Pick, TFunction<bool()> IsChosen)
    {
        Menu.AddMenuEntry(Label, Tooltip, FSlateIcon(),
                          FUIAction(FExecuteAction::CreateLambda(MoveTemp(Pick)), FCanExecuteAction(), FIsActionChecked::CreateLambda(MoveTemp(IsChosen))),
                          NAME_None, EUserInterfaceActionType::RadioButton);
    }
}

TSharedRef<SWidget> FFXStandInMenu::Make(TSharedRef<IFFXStandInTarget> Target)
{
    FMenuBuilder Menu(/*bInShouldCloseWindowAfterMenuSelection*/ false, nullptr);

    AddChoice(Menu, INVTEXT("FFX's effect"), INVTEXT("Remove this row's rules: FFX's own effect shows, unless a broader row's rule covers it."),
              [Target] { Target->Remove(); },
              [Target] { return Target->OwnRules().IsEmpty(); });
    AddChoice(Menu, INVTEXT("Hide only"), INVTEXT("Hide FFX's effect and show nothing in its place."),
              [Target] { Target->HideOnly(); },
              [Target] { return OnlyHides(*Target); });

    TArray<TSoftClassPtr<AActor>> Picked;
    for (const FFFXEffectRule& Rule : Target->OwnRules()) Picked.AddUnique(Rule.ReplacedBy);

    Menu.BeginSection(NAME_None, INVTEXT("Actor Blueprints"));
    FFXReplacedByMenu::AddChecklist(Menu, Picked,
                                    [Target](const TSoftClassPtr<AActor>& Class) { return Spawns(*Target, Class); },
                                    [Target](const TSoftClassPtr<AActor>& Class, bool bTicked) { Target->SetStandIn(Class, bTicked); });
    Menu.EndSection();

    return Menu.MakeWidget(nullptr, StandInMenuMaxHeight);
}

#endif
