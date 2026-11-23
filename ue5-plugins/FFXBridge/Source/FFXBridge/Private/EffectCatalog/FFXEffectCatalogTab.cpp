#include "EffectCatalog/FFXEffectCatalogTab.h"

#if WITH_EDITOR

#include "EffectCatalog/SFFXEffectCatalog.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "HAL/IConsoleManager.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"

namespace
{
    const FName TabName(TEXT("FFXEffectCatalog"));
    const FName MenuOwner(TEXT("FFXEffectCatalog"));
    const FText TabLabel = INVTEXT("FFX Effects");
    const FText TabTooltip = INVTEXT("FFX's battle effects, spells and field effects: pick what UE5 shows in place of each one.");

    FDelegateHandle EffectCatalogTabStartupHandle;
    TUniquePtr<FAutoConsoleCommand> OpenCommand;

    void OpenTab()
    {
        FGlobalTabmanager::Get()->TryInvokeTab(TabName);
    }

    void RegisterEffectCatalogTabMenus()
    {
        const FToolMenuOwnerScoped OwnerScoped(MenuOwner);
        const FSlateIcon Icon(FAppStyle::GetAppStyleSetName(), "Icons.Particles");

        UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User");
        Toolbar->FindOrAddSection("FFXBridge").AddEntry(FToolMenuEntry::InitToolBarButton(
            "OpenFFXEffects", FUIAction(FExecuteAction::CreateStatic(&OpenTab)), TabLabel, TabTooltip, Icon));

        UToolMenu* Tools = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
        Tools->FindOrAddSection("FFXBridge", INVTEXT("FFX Bridge")).AddMenuEntry(
            "OpenFFXEffects", TabLabel, TabTooltip, Icon, FUIAction(FExecuteAction::CreateStatic(&OpenTab)));
    }
}

void FFXEffectCatalogTab::Register()
{
    FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabName, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
    {
        return SNew(SDockTab).TabRole(ETabRole::NomadTab)[ SNew(SFFXEffectCatalog) ];
    }))
        .SetDisplayName(TabLabel)
        .SetTooltipText(TabTooltip)
        .SetMenuType(ETabSpawnerMenuType::Hidden);

    EffectCatalogTabStartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterEffectCatalogTabMenus));
    OpenCommand = MakeUnique<FAutoConsoleCommand>(TEXT("ffx.Effects"), TEXT("Opens the FFX Effects tab."),
                                                  FConsoleCommandDelegate::CreateStatic(&OpenTab));
}

void FFXEffectCatalogTab::Unregister()
{
    OpenCommand.Reset();
    UToolMenus::UnRegisterStartupCallback(EffectCatalogTabStartupHandle);
    if (UToolMenus* Menus = UToolMenus::TryGet()) Menus->UnregisterOwner(MenuOwner);
    if (FSlateApplication::IsInitialized()) FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabName);
}

#endif
