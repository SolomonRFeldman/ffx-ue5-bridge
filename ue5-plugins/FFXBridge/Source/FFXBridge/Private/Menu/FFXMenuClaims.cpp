#include "Menu/FFXMenuClaims.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Menu/FFXDefaultMenu.h"
#include "Menu/FFXMenu.h"
#include "Mods/FFXModLoadOrder.h"

namespace
{
    bool IsAuthoredClass(const FTopLevelAssetPath& Class)
    {
        const FString Name = Class.GetAssetName().ToString();
        return !Class.GetPackageName().ToString().StartsWith(TEXT("/Script/")) && !Name.StartsWith(TEXT("SKEL_")) && !Name.StartsWith(TEXT("REINST_"));
    }

    // Bot: Highest priority first; each entry is one mod's UFFXMenu Blueprints.
    TArray<TArray<FTopLevelAssetPath>> GatherClaimsByMod()
    {
        const FFXModLoadOrder LoadOrder = FFXModLoadOrder::Read();

        TSet<FTopLevelAssetPath> Derived;
        IAssetRegistry::GetChecked().GetDerivedClassNames({ UFFXMenu::StaticClass()->GetClassPathName() }, {}, Derived);

        TMap<int32, TArray<FTopLevelAssetPath>> ByPriority;
        for (const FTopLevelAssetPath& Class : Derived)
        {
            if (!IsAuthoredClass(Class)) continue;

            const FString PackageName = Class.GetPackageName().ToString();
            const TOptional<int32> Priority = LoadOrder.PriorityOfPackage(PackageName);
            if (!Priority)
            {
                UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [mods] '%s' ships a menu (%s) but is not listed in %s; it is ignored."),
                       *FFXModLoadOrder::MountRootOf(PackageName), *PackageName, *FFXModLoadOrder::FilePath());
                continue;
            }
            ByPriority.FindOrAdd(*Priority).Add(Class);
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
