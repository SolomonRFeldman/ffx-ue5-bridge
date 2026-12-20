#include "CharacterSource/FFXReplacedByMenu.h"

#if WITH_EDITOR

#include "AssetRegistry/AssetRegistryModule.h"
#include "CharacterSource/FFXSourceCatalog.h"
#include "Engine/Blueprint.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Misc/PackageName.h"
#include "Mods/FFXModLoadOrder.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "StandIns/FFXStandInDiscovery.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const uint32 ReplacedByMenuMaxHeight = 500;

    struct FActorBlueprint
    {
        FText Name;
        TSoftClassPtr<AActor> Class;
    };

    bool IsMissing(const TSoftClassPtr<AActor>& Class)
    {
        return !Class.Get() && !FPackageName::DoesPackageExist(Class.ToSoftObjectPath().GetLongPackageName());
    }

    // Bot: Every actor Blueprint under /Root by name, read from the asset registry so none loads.
    TArray<FActorBlueprint> ActorBlueprints(const FString& Root)
    {
        const IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();

        TSet<FTopLevelAssetPath> ActorClasses;
        Registry.GetDerivedClassNames({ AActor::StaticClass()->GetClassPathName() }, {}, ActorClasses);

        FARFilter Filter;
        Filter.ClassPaths.Add(UBlueprint::StaticClass()->GetClassPathName());
        Filter.bRecursiveClasses = true;
        Filter.PackagePaths.Add(*(TEXT("/") + Root));
        Filter.bRecursivePaths = true;
        TArray<FAssetData> Assets;
        Registry.GetAssets(Filter, Assets);

        TArray<FActorBlueprint> Blueprints;
        for (const FAssetData& Asset : Assets)
        {
            const FSoftObjectPath GeneratedClass = FFXStandInDiscovery::GeneratedClassOf(Asset);
            if (!GeneratedClass.IsValid() || !ActorClasses.Contains(GeneratedClass.GetAssetPath())) continue;
            Blueprints.Add({ FText::FromName(Asset.AssetName), TSoftClassPtr<AActor>(GeneratedClass) });
        }
        Blueprints.Sort([](const FActorBlueprint& A, const FActorBlueprint& B) { return A.Name.CompareTo(B.Name) < 0; });
        return Blueprints;
    }
}

FString FFXReplacedByMenu::ClassName(const TSoftClassPtr<AActor>& Class)
{
    FString Name = Class.GetAssetName();
    Name.RemoveFromEnd(TEXT("_C"));
    return Name;
}

FString FFXReplacedByMenu::JoinNames(TConstArrayView<TSoftClassPtr<AActor>> Classes)
{
    return FString::JoinBy(Classes, TEXT(" + "), [](const TSoftClassPtr<AActor>& Class) { return ClassName(Class); });
}

FString FFXReplacedByMenu::InGameNote(TConstArrayView<TSoftClassPtr<AActor>> Playing)
{
    TArray<FString> Names;
    for (const TSoftClassPtr<AActor>& Class : Playing)
    {
        const FSoftObjectPath Path = Class.ToSoftObjectPath();
        if (!UFFXReplacementSubsystem::Get().IsInAuthoringRoot(Path))
        {
            Names.AddUnique(FString::Printf(TEXT("%s (%s)"), *ClassName(Class), *FFXModLoadOrder::LabelOf(FFXModLoadOrder::MountRootOf(Path))));
        }
    }
    return Names.IsEmpty() ? FString() : TEXT("in game: ") + FString::Join(Names, TEXT(" + "));
}

void FFXReplacedByMenu::AddChecklist(FMenuBuilder& Menu, TConstArrayView<TSoftClassPtr<AActor>> Picked, TFunction<bool(const TSoftClassPtr<AActor>&)> IsTicked,
                                     TFunction<void(const TSoftClassPtr<AActor>&, bool)> SetTicked)
{
    const FString& Root = UFFXReplacementSubsystem::Get().GetAuthoringRoot();
    const TArray<FActorBlueprint> Blueprints = ActorBlueprints(Root);

    const auto AddToggle = [&Menu, &IsTicked, &SetTicked](const FText& Name, const TSoftClassPtr<AActor>& Class)
    {
        Menu.AddMenuEntry(Name, FText::FromString(Class.ToString()), FSlateIcon(),
                          FUIAction(FExecuteAction::CreateLambda([IsTicked, SetTicked, Class] { SetTicked(Class, !IsTicked(Class)); }),
                                    FCanExecuteAction(),
                                    FIsActionChecked::CreateLambda([IsTicked, Class] { return IsTicked(Class); })),
                          NAME_None, EUserInterfaceActionType::ToggleButton);
    };

    for (const TSoftClassPtr<AActor>& Class : Picked)
    {
        const bool bListed = Blueprints.ContainsByPredicate([&Class](const FActorBlueprint& Listed) { return Listed.Class == Class; });
        if (bListed) continue;
        AddToggle(FText::FromString(IsMissing(Class) ? ClassName(Class) + TEXT(" (missing)") : ClassName(Class)), Class);
    }

    Menu.BeginSection(NAME_None, FText::FromString(FString::Printf(TEXT("%s Blueprints"), *FFXModLoadOrder::LabelOf(Root))));
    if (Blueprints.IsEmpty()) Menu.AddWidget(SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("No actor Blueprints in /%s."), *Root))), FText::GetEmpty());
    for (const FActorBlueprint& Blueprint : Blueprints) AddToggle(Blueprint.Name, Blueprint.Class);
    Menu.EndSection();
}

TSharedRef<SWidget> FFXReplacedByMenu::Make(const FString& ModelPath, TSharedRef<FFFXCatalogReplacements> Replacements)
{
    FMenuBuilder Menu(/*bInShouldCloseWindowAfterMenuSelection*/ false, nullptr);
    const FFFXCatalogReplacements::FState* State = Replacements->Find(ModelPath);
    AddChecklist(Menu, State ? TConstArrayView<TSoftClassPtr<AActor>>(State->ReplacedBy) : TConstArrayView<TSoftClassPtr<AActor>>(),
                 [Replacements, ModelPath](const TSoftClassPtr<AActor>& Class) { return Replacements->IsReplacedBy(ModelPath, Class); },
                 [Replacements, ModelPath](const TSoftClassPtr<AActor>& Class, bool bTicked) { Replacements->SetReplacedBy(ModelPath, Class, bTicked); });
    return Menu.MakeWidget(nullptr, ReplacedByMenuMaxHeight);
}

FText FFXReplacedByMenu::Label(const FString& ModelPath, const FFFXCatalogReplacements& Replacements)
{
    const FFFXCatalogReplacements::FState* State = Replacements.Find(ModelPath);
    const FString Own = State ? JoinNames(State->ReplacedBy) : FString(TEXT("FFX's actor"));
    const FString InGame = InGameNote(Replacements.PlayingElsewhere(ModelPath));
    return FText::FromString(InGame.IsEmpty() ? Own : FString::Printf(TEXT("%s · %s"), *Own, *InGame));
}

#endif
