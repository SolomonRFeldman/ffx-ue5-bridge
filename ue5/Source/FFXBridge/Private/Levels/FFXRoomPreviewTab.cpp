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
    const FName RoomsTabName(TEXT("FFXRooms"));
    const FName RoomsMenuOwner(TEXT("FFXRooms"));
    const FText RoomsTabLabel = INVTEXT("FFX Rooms");
    const FText RoomsTabTooltip = INVTEXT("Preview the base and other mods' levels around the room level you have open, and which of its actors their claims hide.");

    FDelegateHandle RoomsTabStartupHandle;
    TUniquePtr<FAutoConsoleCommand> OpenRoomsCommand;

    void OpenRoomsTab()
    {
        FGlobalTabmanager::Get()->TryInvokeTab(RoomsTabName);
    }

    void RegisterRoomsTabMenus()
    {
        const FToolMenuOwnerScoped OwnerScoped(RoomsMenuOwner);
        const FSlateIcon Icon(FAppStyle::GetAppStyleSetName(), "Icons.Layout");

        UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User");
        Toolbar->FindOrAddSection("FFXBridge").AddEntry(FToolMenuEntry::InitToolBarButton(
            "OpenFFXRooms", FUIAction(FExecuteAction::CreateStatic(&OpenRoomsTab)), RoomsTabLabel, RoomsTabTooltip, Icon));

        UToolMenu* Tools = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
        Tools->FindOrAddSection("FFXBridge", INVTEXT("FFX Bridge")).AddMenuEntry(
            "OpenFFXRooms", RoomsTabLabel, RoomsTabTooltip, Icon, FUIAction(FExecuteAction::CreateStatic(&OpenRoomsTab)));
    }
}

void FFXRoomPreviewTab::Register()
{
    FFXRoomPreview::Register();

    FGlobalTabmanager::Get()->RegisterNomadTabSpawner(RoomsTabName, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
    {
        return SNew(SDockTab).TabRole(ETabRole::NomadTab)[ SNew(SFFXRoomPreview) ];
    }))
        .SetDisplayName(RoomsTabLabel)
        .SetTooltipText(RoomsTabTooltip)
        .SetMenuType(ETabSpawnerMenuType::Hidden);

    RoomsTabStartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterRoomsTabMenus));
    OpenRoomsCommand = MakeUnique<FAutoConsoleCommand>(TEXT("ffx.Rooms"), TEXT("Opens the FFX Rooms tab."),
                                                  FConsoleCommandDelegate::CreateStatic(&OpenRoomsTab));
}

void FFXRoomPreviewTab::Unregister()
{
    OpenRoomsCommand.Reset();
    UToolMenus::UnRegisterStartupCallback(RoomsTabStartupHandle);
    if (UToolMenus* Menus = UToolMenus::TryGet()) Menus->UnregisterOwner(RoomsMenuOwner);
    if (FSlateApplication::IsInitialized()) FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(RoomsTabName);
    FFXRoomPreview::Unregister();
}

#endif
