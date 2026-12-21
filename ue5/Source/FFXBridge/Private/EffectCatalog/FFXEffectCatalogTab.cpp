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
    const FName EffectCatalogTabName(TEXT("FFXEffectCatalog"));
    const FName EffectCatalogMenuOwner(TEXT("FFXEffectCatalog"));
    const FText EffectCatalogTabLabel = INVTEXT("FFX Effects");
    const FText EffectCatalogTabTooltip = INVTEXT("FFX's battle effects, spells and field effects: pick what UE5 shows in place of each one.");

    FDelegateHandle EffectCatalogTabStartupHandle;
    TUniquePtr<FAutoConsoleCommand> OpenEffectCatalogCommand;

    void OpenEffectCatalogTab()
    {
        FGlobalTabmanager::Get()->TryInvokeTab(EffectCatalogTabName);
    }

    void RegisterEffectCatalogTabMenus()
    {
        const FToolMenuOwnerScoped OwnerScoped(EffectCatalogMenuOwner);
        const FSlateIcon Icon(FAppStyle::GetAppStyleSetName(), "Icons.Particles");

        UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User");
        Toolbar->FindOrAddSection("FFXBridge").AddEntry(FToolMenuEntry::InitToolBarButton(
            "OpenFFXEffects", FUIAction(FExecuteAction::CreateStatic(&OpenEffectCatalogTab)), EffectCatalogTabLabel, EffectCatalogTabTooltip, Icon));

        UToolMenu* Tools = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
        Tools->FindOrAddSection("FFXBridge", INVTEXT("FFX Bridge")).AddMenuEntry(
            "OpenFFXEffects", EffectCatalogTabLabel, EffectCatalogTabTooltip, Icon, FUIAction(FExecuteAction::CreateStatic(&OpenEffectCatalogTab)));
    }
}

void FFXEffectCatalogTab::Register()
{
    FGlobalTabmanager::Get()->RegisterNomadTabSpawner(EffectCatalogTabName, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
    {
        return SNew(SDockTab).TabRole(ETabRole::NomadTab)[ SNew(SFFXEffectCatalog) ];
    }))
        .SetDisplayName(EffectCatalogTabLabel)
        .SetTooltipText(EffectCatalogTabTooltip)
        .SetMenuType(ETabSpawnerMenuType::Hidden);

    EffectCatalogTabStartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterEffectCatalogTabMenus));
    OpenEffectCatalogCommand = MakeUnique<FAutoConsoleCommand>(TEXT("ffx.Effects"), TEXT("Opens the FFX Effects tab."),
                                                  FConsoleCommandDelegate::CreateStatic(&OpenEffectCatalogTab));
}

void FFXEffectCatalogTab::Unregister()
{
    OpenEffectCatalogCommand.Reset();
    UToolMenus::UnRegisterStartupCallback(EffectCatalogTabStartupHandle);
    if (UToolMenus* Menus = UToolMenus::TryGet()) Menus->UnregisterOwner(EffectCatalogMenuOwner);
    if (FSlateApplication::IsInitialized()) FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(EffectCatalogTabName);
}

#endif
