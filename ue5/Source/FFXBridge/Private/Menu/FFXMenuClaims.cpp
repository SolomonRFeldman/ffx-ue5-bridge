#include "Menu/FFXMenuClaims.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/BlueprintSupport.h"
#include "Menu/FFXDefaultMenu.h"
#include "Menu/FFXMenu.h"
#include "Misc/PackageName.h"
#include "Mods/FFXModLoadOrder.h"
#include "StandIns/FFXStandInDiscovery.h"

namespace
{
    // Bot: Asked by asset, as a packaged game has no WidgetBlueprint class and so its registry knows no widget Blueprint's children.
    TArray<FAssetData> GatherMenuBlueprints()
    {
        TArray<FAssetData> Blueprints;
        IAssetRegistry::GetChecked().GetAssetsByClass(FTopLevelAssetPath(TEXT("/Script/UMGEditor"), TEXT("WidgetBlueprint")), Blueprints);
        return Blueprints.FilterByPredicate([](const FAssetData& Blueprint)
        {
            const FString NativeParent = FPackageName::ExportTextPathToObjectPath(Blueprint.GetTagValueRef<FString>(FBlueprintTags::NativeParentClassPath));
            const UClass* Class = FindObject<UClass>(nullptr, *NativeParent);
            return Class && Class->IsChildOf<UFFXMenu>();
        });
    }

    // Bot: Highest priority first; each entry is one mod's UFFXMenu Blueprints.
    TArray<TArray<FTopLevelAssetPath>> GatherClaimsByMod()
    {
        const FFXModLoadOrder LoadOrder = FFXModLoadOrder::Read();

        TMap<int32, TArray<FTopLevelAssetPath>> ByPriority;
        for (const FAssetData& Blueprint : GatherMenuBlueprints())
        {
            const FString PackageName = Blueprint.PackageName.ToString();
            const TOptional<int32> Priority = LoadOrder.PriorityOfPackage(PackageName);
            if (!Priority)
            {
                FFXModLoadOrder::ReportUnlisted(PackageName, TEXT("menus"));
                continue;
            }
            ByPriority.FindOrAdd(*Priority).Add(FFXStandInDiscovery::GeneratedClassOf(Blueprint).GetAssetPath());
        }

        ByPriority.KeySort([](int32 A, int32 B) { return A > B; });
        TArray<TArray<FTopLevelAssetPath>> Claims;
        ByPriority.GenerateValueArray(Claims);
        return Claims;
    }

    // Bot: A mod's menu is its one concrete UFFXMenu Blueprint that no other of its menus derives from; an abstract base or
    // a parent of another menu is a building block, not a claim.
    TArray<UClass*> ShownMenusOf(const TArray<FTopLevelAssetPath>& ModClasses)
    {
        TArray<UClass*> Loaded;
        for (const FTopLevelAssetPath& Class : ModClasses)
        {
            if (UClass* Menu = TSoftClassPtr<UFFXMenu>(FSoftObjectPath(Class)).LoadSynchronous()) Loaded.Add(Menu);
            else UE_LOG(LogTemp, Error, TEXT("FFXBridge: [mods] the menu %s didn't load."), *Class.ToString());
        }

        return Loaded.FilterByPredicate([&Loaded](const UClass* Menu)
        {
            const bool bIsParent = Loaded.ContainsByPredicate([Menu](const UClass* Other) { return Other != Menu && Other->IsChildOf(Menu); });
            return !Menu->HasAnyClassFlags(CLASS_Abstract) && !bIsParent;
        });
    }
}

TSubclassOf<UFFXMenu> FFXMenuClaims::Winner()
{
    for (const TArray<FTopLevelAssetPath>& ModClasses : GatherClaimsByMod())
    {
        const TArray<UClass*> Shown = ShownMenusOf(ModClasses);
        if (Shown.IsEmpty()) continue;

        if (Shown.Num() > 1)
        {
            UE_LOG(LogTemp, Error, TEXT("FFXBridge: [mods] %s and %s both claim the menu slot from '%s'; the plain menu shows instead."),
                   *Shown[0]->GetPathName(), *Shown[1]->GetPathName(), *FFXModLoadOrder::MountRootOf(Shown[0]->GetPackage()->GetName()));
            return UFFXDefaultMenu::StaticClass();
        }
        return Shown[0];
    }
    return UFFXDefaultMenu::StaticClass();
}
