#include "Levels/FFXRoomPreviewTab.h"

#if WITH_EDITOR

#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "HAL/IConsoleManager.h"
#include "Levels/FFXRoomPreview.h"
#include "Levels/SFFXRoomPreview.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"

namespace
{
    const FName TabName(TEXT("FFXRooms"));
    const FName MenuOwner(TEXT("FFXRooms"));
    const FText TabLabel = INVTEXT("FFX Rooms");
    const FText TabTooltip = INVTEXT("Preview the base and other mods' levels around the room level you have open, and which of its actors their claims hide.");

    FDelegateHandle RoomsTabStartupHandle;
    TUniquePtr<FAutoConsoleCommand> OpenCommand;

    void OpenTab()
    {
        FGlobalTabmanager::Get()->TryInvokeTab(TabName);
    }

    void RegisterRoomsTabMenus()
    {
        const FToolMenuOwnerScoped OwnerScoped(MenuOwner);
        const FSlateIcon Icon(FAppStyle::GetAppStyleSetName(), "Icons.Layout");

        UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User");
        Toolbar->FindOrAddSection("FFXBridge").AddEntry(FToolMenuEntry::InitToolBarButton(
            "OpenFFXRooms", FUIAction(FExecuteAction::CreateStatic(&OpenTab)), TabLabel, TabTooltip, Icon));

        UToolMenu* Tools = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
        Tools->FindOrAddSection("FFXBridge", INVTEXT("FFX Bridge")).AddMenuEntry(
            "OpenFFXRooms", TabLabel, TabTooltip, Icon, FUIAction(FExecuteAction::CreateStatic(&OpenTab)));
    }
}

void FFXRoomPreviewTab::Register()
{
    FFXRoomPreview::Register();

    FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabName, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
    {
        return SNew(SDockTab).TabRole(ETabRole::NomadTab)[ SNew(SFFXRoomPreview) ];
    }))
        .SetDisplayName(TabLabel)
        .SetTooltipText(TabTooltip)
        .SetMenuType(ETabSpawnerMenuType::Hidden);

    RoomsTabStartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterRoomsTabMenus));
    OpenCommand = MakeUnique<FAutoConsoleCommand>(TEXT("ffx.Rooms"), TEXT("Opens the FFX Rooms tab."),
                                                  FConsoleCommandDelegate::CreateStatic(&OpenTab));
}

void FFXRoomPreviewTab::Unregister()
{
    OpenCommand.Reset();
    UToolMenus::UnRegisterStartupCallback(RoomsTabStartupHandle);
    if (UToolMenus* Menus = UToolMenus::TryGet()) Menus->UnregisterOwner(MenuOwner);
    if (FSlateApplication::IsInitialized()) FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabName);
    FFXRoomPreview::Unregister();
}

#endif
