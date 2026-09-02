#include "CharacterSource/FFXSourceCatalogTab.h"

#if WITH_EDITOR

#include "CharacterSource/SFFXSourceCatalog.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"

namespace
{
    const FName CatalogTabName(TEXT("FFXSourceCatalog"));
    const FName CatalogOwner(TEXT("FFXSourceCatalog"));
    const FText CatalogTabLabel = INVTEXT("FFX Actors");
    const FText CatalogTabTooltip = INVTEXT("List of actors dumped from FFX. Mount them to view in editor or mark them as replaced by an unreal asset.");

    FDelegateHandle CatalogStartupHandle;

    void OpenCatalogTab()
    {
        FGlobalTabmanager::Get()->TryInvokeTab(CatalogTabName);
    }

    void RegisterCatalogMenus()
    {
        const FToolMenuOwnerScoped OwnerScoped(CatalogOwner);
        const FSlateIcon Icon(FAppStyle::GetAppStyleSetName(), "Icons.Package");

        UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User");
        Toolbar->FindOrAddSection("FFXBridge").AddEntry(FToolMenuEntry::InitToolBarButton(
            "OpenFFXCatalog", FUIAction(FExecuteAction::CreateStatic(&OpenCatalogTab)), CatalogTabLabel, CatalogTabTooltip, Icon));

        UToolMenu* Tools = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
        Tools->FindOrAddSection("FFXBridge", INVTEXT("FFX Bridge")).AddMenuEntry(
            "OpenFFXCatalog", CatalogTabLabel, CatalogTabTooltip, Icon, FUIAction(FExecuteAction::CreateStatic(&OpenCatalogTab)));
    }
}

void FFXSourceCatalogTab::Register()
{
    FGlobalTabmanager::Get()->RegisterNomadTabSpawner(CatalogTabName, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
    {
        return SNew(SDockTab).TabRole(ETabRole::NomadTab)[ SNew(SFFXSourceCatalog) ];
    }))
        .SetDisplayName(CatalogTabLabel)
        .SetTooltipText(CatalogTabTooltip)
        .SetMenuType(ETabSpawnerMenuType::Hidden);

    CatalogStartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterCatalogMenus));
}

void FFXSourceCatalogTab::Unregister()
{
    UToolMenus::UnRegisterStartupCallback(CatalogStartupHandle);
    if (UToolMenus* Menus = UToolMenus::TryGet()) Menus->UnregisterOwner(CatalogOwner);
    if (FSlateApplication::IsInitialized()) FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(CatalogTabName);
}

#endif
