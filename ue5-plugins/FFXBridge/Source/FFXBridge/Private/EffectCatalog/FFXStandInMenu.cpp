#include "EffectCatalog/FFXStandInMenu.h"

#if WITH_EDITOR

#include "AssetRegistry/AssetRegistryModule.h"
#include "CharacterSource/FFXReplacedByMenu.h"
#include "EffectCatalog/FFXBattleEffectRuleIndex.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "NiagaraSystem.h"

namespace
{
    const uint32 MenuMaxHeight = 500;

    // Bot: Read from the asset registry, so no system loads until one is picked.
    TArray<FAssetData> NiagaraSystems()
    {
        const IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();

        FARFilter Filter;
        Filter.ClassPaths.Add(UNiagaraSystem::StaticClass()->GetClassPathName());
        Filter.PackagePaths.Add(TEXT("/Game"));
        Filter.bRecursivePaths = true;
        TArray<FAssetData> Assets;
        Registry.GetAssets(Filter, Assets);
        Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
        return Assets;
    }

    using FRule = FFFXBattleEffectRuleIndex::FRule;

    TArray<FRule> OwnRules(const FFFXBattleEffectRuleIndex& Rules, const TArray<int32>& Keys)
    {
        TArray<FRule> Own;
        for (const FRule* Rule : Rules.Listing(Keys)) Own.Add(*Rule);
        return Own;
    }

    bool IsShown(const FFFXBattleEffectRuleIndex& Rules, const TArray<int32>& Keys, const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
    {
        return OwnRules(Rules, Keys).ContainsByPredicate([&](const FRule& Rule)
        {
            return Rule.bEnabled && Rule.Niagara == Niagara && Rule.ReplacedBy == ReplacedBy;
        });
    }

    bool OnlyHides(const FFFXBattleEffectRuleIndex& Rules, const TArray<int32>& Keys)
    {
        const TArray<FRule> AtKey = OwnRules(Rules, Keys);
        const auto Spawns = [](const FRule& Rule) { return !Rule.Niagara.IsNull() || !Rule.ReplacedBy.IsNull(); };
        return AtKey.ContainsByPredicate([&](const FRule& Rule) { return Rule.bEnabled && !Spawns(Rule); })
            && !AtKey.ContainsByPredicate([&](const FRule& Rule) { return Rule.bEnabled && Spawns(Rule); });
    }

    void AddChoice(FMenuBuilder& Menu, const FText& Label, const FText& Tooltip, TFunction<void()> Pick, TFunction<bool()> IsChosen)
    {
        Menu.AddMenuEntry(Label, Tooltip, FSlateIcon(),
                          FUIAction(FExecuteAction::CreateLambda(MoveTemp(Pick)), FCanExecuteAction(), FIsActionChecked::CreateLambda(MoveTemp(IsChosen))),
                          NAME_None, EUserInterfaceActionType::RadioButton);
    }

    void AddStandIn(FMenuBuilder& Menu, const TSharedRef<FFFXBattleEffectRuleIndex>& Rules, const TArray<int32>& Keys, const FString& Name, const FText& Label,
                    const FString& Path, const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
    {
        Menu.AddMenuEntry(Label, FText::FromString(Path), FSlateIcon(),
                          FUIAction(FExecuteAction::CreateLambda([Rules, Keys, Name, Niagara, ReplacedBy]
                                    {
                                        Rules->SetStandIn(Keys, Name, Niagara, ReplacedBy, !IsShown(*Rules, Keys, Niagara, ReplacedBy));
                                    }),
                                    FCanExecuteAction(),
                                    FIsActionChecked::CreateLambda([Rules, Keys, Niagara, ReplacedBy] { return IsShown(*Rules, Keys, Niagara, ReplacedBy); })),
                          NAME_None, EUserInterfaceActionType::ToggleButton);
    }
}

TSharedRef<SWidget> FFXStandInMenu::Make(TArray<int32> RuleKeys, FString Name, TSharedRef<FFFXBattleEffectRuleIndex> Rules)
{
    FMenuBuilder Menu(/*bInShouldCloseWindowAfterMenuSelection*/ false, nullptr);

    AddChoice(Menu, INVTEXT("FFX's effect"), INVTEXT("Remove this row's rules: FFX's own effect shows, unless a broader row's rule covers it."),
              [Rules, RuleKeys] { Rules->Remove(RuleKeys); },
              [Rules, RuleKeys] { return Rules->Listing(RuleKeys).IsEmpty(); });
    AddChoice(Menu, INVTEXT("Hide only"), INVTEXT("Hide FFX's effect and show nothing in its place."),
              [Rules, RuleKeys, Name] { Rules->HideOnly(RuleKeys, Name); },
              [Rules, RuleKeys] { return OnlyHides(*Rules, RuleKeys); });

    // Bot: The row's stand-ins the /Game lists lack (engine or plugin content, deleted assets) go first, so each can
    // still be unticked.
    const TArray<FAssetData> Systems = NiagaraSystems();
    const TArray<FFXReplacedByMenu::FActorBlueprint> Blueprints = FFXReplacedByMenu::ActorBlueprints();
    TArray<FRule> Unlisted;
    for (const FRule& Rule : OwnRules(*Rules, RuleKeys))
    {
        if (Rule.Niagara.IsNull() == Rule.ReplacedBy.IsNull()) continue;
        const bool bListed = !Rule.Niagara.IsNull()
            ? Systems.ContainsByPredicate([&Rule](const FAssetData& Asset) { return Asset.GetSoftObjectPath() == Rule.Niagara.ToSoftObjectPath(); })
            : Blueprints.ContainsByPredicate([&Rule](const FFXReplacedByMenu::FActorBlueprint& Blueprint) { return Blueprint.Class == Rule.ReplacedBy; });
        const bool bAdded = Unlisted.ContainsByPredicate([&Rule](const FRule& Added) { return Added.Niagara == Rule.Niagara && Added.ReplacedBy == Rule.ReplacedBy; });
        if (!bListed && !bAdded) Unlisted.Add(Rule);
    }

    Menu.BeginSection(NAME_None, INVTEXT("Niagara systems"));
    for (const FRule& Rule : Unlisted)
    {
        if (!Rule.Niagara.IsNull()) AddStandIn(Menu, Rules, RuleKeys, Name, FText::FromString(Rule.Niagara.GetAssetName()), Rule.Niagara.ToString(), Rule.Niagara, nullptr);
    }
    for (const FAssetData& Asset : Systems)
    {
        AddStandIn(Menu, Rules, RuleKeys, Name, FText::FromName(Asset.AssetName), Asset.PackageName.ToString(),
                   TSoftObjectPtr<UNiagaraSystem>(Asset.GetSoftObjectPath()), nullptr);
    }
    Menu.EndSection();

    Menu.BeginSection(NAME_None, INVTEXT("Actor Blueprints"));
    for (const FRule& Rule : Unlisted)
    {
        if (Rule.ReplacedBy.IsNull()) continue;
        FString BlueprintName = Rule.ReplacedBy.GetAssetName();
        BlueprintName.RemoveFromEnd(TEXT("_C"));
        AddStandIn(Menu, Rules, RuleKeys, Name, FText::FromString(BlueprintName), Rule.ReplacedBy.ToString(), nullptr, Rule.ReplacedBy);
    }
    for (const FFXReplacedByMenu::FActorBlueprint& Blueprint : Blueprints)
    {
        AddStandIn(Menu, Rules, RuleKeys, Name, Blueprint.Name, Blueprint.Class.ToString(), nullptr, Blueprint.Class);
    }
    Menu.EndSection();

    return Menu.MakeWidget(nullptr, MenuMaxHeight);
}

#endif
