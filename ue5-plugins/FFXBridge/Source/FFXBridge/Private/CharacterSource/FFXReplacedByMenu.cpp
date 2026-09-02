#include "CharacterSource/FFXReplacedByMenu.h"

#if WITH_EDITOR

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/BlueprintSupport.h"
#include "CharacterSource/FFXSourceCatalog.h"
#include "Engine/Blueprint.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "GameFramework/Actor.h"
#include "Misc/PackageName.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const uint32 MenuMaxHeight = 500;

    struct FActorBlueprint
    {
        FText Name;
        TSoftClassPtr<AActor> Class;
    };

    bool IsMissing(const TSoftClassPtr<AActor>& Class)
    {
        return !Class.Get() && !FPackageName::DoesPackageExist(Class.ToSoftObjectPath().GetLongPackageName());
    }

    FString BlueprintName(const TSoftClassPtr<AActor>& Class)
    {
        FString Name = Class.GetAssetName();
        Name.RemoveFromEnd(TEXT("_C"));
        return Name;
    }

    // Bot: Read from the asset registry, so no Blueprint loads until one is picked.
    TArray<FActorBlueprint> ActorBlueprints()
    {
        const IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();

        TSet<FTopLevelAssetPath> ActorClasses;
        Registry.GetDerivedClassNames({ AActor::StaticClass()->GetClassPathName() }, {}, ActorClasses);

        FARFilter Filter;
        Filter.ClassPaths.Add(UBlueprint::StaticClass()->GetClassPathName());
        Filter.bRecursiveClasses = true;
        Filter.PackagePaths.Add(TEXT("/Game"));
        Filter.bRecursivePaths = true;
        TArray<FAssetData> Assets;
        Registry.GetAssets(Filter, Assets);

        TArray<FActorBlueprint> Blueprints;
        for (const FAssetData& Asset : Assets)
        {
            const FTopLevelAssetPath GeneratedClass(FPackageName::ExportTextPathToObjectPath(Asset.GetTagValueRef<FString>(FBlueprintTags::GeneratedClassPath)));
            if (!GeneratedClass.IsValid() || !ActorClasses.Contains(GeneratedClass)) continue;
            Blueprints.Add({ FText::FromName(Asset.AssetName), TSoftClassPtr<AActor>(FSoftObjectPath(GeneratedClass)) });
        }
        Blueprints.Sort([](const FActorBlueprint& A, const FActorBlueprint& B) { return A.Name.CompareTo(B.Name) < 0; });
        return Blueprints;
    }
}

TSharedRef<SWidget> FFXReplacedByMenu::Make(const FString& ModelPath, TSharedRef<FFFXCatalogReplacements> Replacements)
{
    FMenuBuilder Menu(/*bInShouldCloseWindowAfterMenuSelection*/ false, nullptr);
    TArray<FActorBlueprint> Blueprints = ActorBlueprints();

    // Bot: The model's picks the /Game list lacks (deleted Blueprints, C++ or plugin classes) go first, so
    // each can still be unchecked.
    if (const FFFXCatalogReplacements::FState* State = Replacements->Find(ModelPath))
    {
        for (const TSoftClassPtr<AActor>& Class : State->ReplacedBy)
        {
            if (Class.IsNull() || Blueprints.ContainsByPredicate([&Class](const FActorBlueprint& Listed) { return Listed.Class == Class; })) continue;
            const FString Name = IsMissing(Class) ? BlueprintName(Class) + TEXT(" (missing)") : BlueprintName(Class);
            Blueprints.Insert({ FText::FromString(Name), Class }, 0);
        }
    }
    if (Blueprints.IsEmpty()) Menu.AddWidget(SNew(STextBlock).Text(INVTEXT("No actor Blueprints in /Game.")), FText::GetEmpty());

    for (const FActorBlueprint& Blueprint : Blueprints)
    {
        const TSoftClassPtr<AActor> Class = Blueprint.Class;
        Menu.AddMenuEntry(
            Blueprint.Name,
            FText::FromString(Class.ToString()),
            FSlateIcon(),
            FUIAction(
                FExecuteAction::CreateLambda([Replacements, ModelPath, Class] { Replacements->SetReplacedBy(ModelPath, Class, !Replacements->IsReplacedBy(ModelPath, Class)); }),
                FCanExecuteAction(),
                FIsActionChecked::CreateLambda([Replacements, ModelPath, Class] { return Replacements->IsReplacedBy(ModelPath, Class); })),
            NAME_None,
            EUserInterfaceActionType::ToggleButton);
    }
    return Menu.MakeWidget(nullptr, MenuMaxHeight);
}

FText FFXReplacedByMenu::Label(const FString& ModelPath, const FFFXCatalogReplacements& Replacements)
{
    TArray<FString> Names;
    if (const FFFXCatalogReplacements::FState* State = Replacements.Find(ModelPath))
    {
        for (const TSoftClassPtr<AActor>& Class : State->ReplacedBy)
        {
            if (!Class.IsNull()) Names.Add(BlueprintName(Class));
        }
    }
    return Names.IsEmpty() ? INVTEXT("None") : FText::FromString(FString::Join(Names, TEXT(", ")));
}

#endif
