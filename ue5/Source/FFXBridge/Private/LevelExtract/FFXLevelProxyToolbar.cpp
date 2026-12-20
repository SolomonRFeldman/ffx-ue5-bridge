#include "LevelExtract/FFXLevelProxyToolbar.h"

#if WITH_EDITOR

#include "FFXEditorNotify.h"
#include "LevelExtract/FFXLevelProxyImport.h"

#include "Editor.h"
#include "HAL/IConsoleManager.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"

namespace
{
    const FName LevelProxyToolbarOwnerName(TEXT("FFXBridge"));

    FDelegateHandle LevelProxyToolbarStartupHandle;
    TUniquePtr<FAutoConsoleCommand> ImportCommand;

    void OnImportClicked(FFXLevelExtractClient& Client)
    {
        UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
        const FString Room = FFXLevelProxyImport::RoomFromEditorWorld(World);

        if (Room.IsEmpty())
        {
            FFXEditorNotify::Show(
                TEXT("The open level is not an FFX room - its name must end in _<folder>, e.g. Besaid_bsil05."),
                false);
            return;
        }

        FFXLevelProxyImport::RequestAndImport(Client, Room);
    }
}

void FFXLevelProxyToolbar::Register(FFXLevelExtractClient& Client)
{
    ImportCommand = MakeUnique<FAutoConsoleCommand>(
        TEXT("ffx.Proxies"),
        TEXT("FFX Proxies: imports the open room's geometry and field effect markers from the running game, as the toolbar button does."),
        FConsoleCommandDelegate::CreateLambda([&Client]() { OnImportClicked(Client); }));

    LevelProxyToolbarStartupHandle = UToolMenus::RegisterStartupCallback(
        FSimpleMulticastDelegate::FDelegate::CreateLambda([&Client]()
        {
            const FToolMenuOwnerScoped OwnerScoped(LevelProxyToolbarOwnerName);

            UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User");
            FToolMenuSection& Section = Toolbar->FindOrAddSection("FFXBridge");

            Section.AddEntry(FToolMenuEntry::InitToolBarButton(
                "ImportFFXProxies",
                FUIAction(FExecuteAction::CreateLambda([&Client]() { OnImportClicked(Client); })),
                INVTEXT("FFX Proxies"),
                INVTEXT("Import this room's source geometry from the running game as transient, clickable proxy actors."),
                FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Import")));
        }));
}

void FFXLevelProxyToolbar::Unregister()
{
    ImportCommand.Reset();
    UToolMenus::UnRegisterStartupCallback(LevelProxyToolbarStartupHandle);

    if (UToolMenus* Menus = UToolMenus::TryGet())
    {
        Menus->UnregisterOwner(LevelProxyToolbarOwnerName);
    }
}

#endif
