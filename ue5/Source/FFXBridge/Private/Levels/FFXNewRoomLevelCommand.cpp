#include "Levels/FFXNewRoomLevelCommand.h"

#if WITH_EDITOR

#include "FFXEditorNotify.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "HAL/IConsoleManager.h"
#include "Levels/FFXRoomCatalog.h"
#include "Levels/FFXRoomLevelCreator.h"
#include "Levels/SFFXNewRoomLevel.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "Widgets/SWindow.h"

namespace
{
    const FName MenuOwner(TEXT("FFXNewRoomLevel"));
    const FText Label = INVTEXT("New FFX Room Level");
    const FText Tooltip = INVTEXT("Make a room level for any FFX room in a mod, and open it.");

    FDelegateHandle StartupHandle;
    TUniquePtr<FAutoConsoleCommand> OpenCommand;

    void OpenWindow()
    {
        FString Problem;
        TArray<FString> Rooms = FFXRoomCatalog::Read(Problem);
        if (Rooms.IsEmpty())
        {
            FFXEditorNotify::Show(Problem, false);
            return;
        }

        const TSharedRef<SWindow> Window = SNew(SWindow)
            .Title(Label)
            .ClientSize(FVector2D(560, 680))
            .SupportsMinimize(false)
            .SupportsMaximize(false);
        const TSharedRef<SFFXNewRoomLevel> Picker = SNew(SFFXNewRoomLevel).Rooms(MoveTemp(Rooms)).Window(Window);
        Window->SetContent(Picker);
        Window->SetWidgetToFocusOnActivate(Picker->GetSearchBox());
        FSlateApplication::Get().AddModalWindow(Window, FGlobalTabmanager::Get()->GetRootWindow());

        if (Picker->GetPicked())
            FFXRoomLevelCreator::CreateAndOpen(*Picker->GetPicked(), UFFXReplacementSubsystem::Get().GetAuthoringRoot());
    }

    void RegisterMenus()
    {
        const FToolMenuOwnerScoped OwnerScoped(MenuOwner);
        const FSlateIcon Icon(FAppStyle::GetAppStyleSetName(), "Icons.Plus");

        UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User");
        Toolbar->FindOrAddSection("FFXBridge").AddEntry(FToolMenuEntry::InitToolBarButton(
            "NewFFXRoomLevel", FUIAction(FExecuteAction::CreateStatic(&OpenWindow)), Label, Tooltip, Icon));

        UToolMenu* Tools = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
        Tools->FindOrAddSection("FFXBridge", INVTEXT("FFX Bridge")).AddMenuEntry(
            "NewFFXRoomLevel", Label, Tooltip, Icon, FUIAction(FExecuteAction::CreateStatic(&OpenWindow)));
    }
}

void FFXNewRoomLevelCommand::Register()
{
    StartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterMenus));
    OpenCommand = MakeUnique<FAutoConsoleCommand>(TEXT("ffx.NewRoomLevel"), TEXT("Opens the New FFX Room Level window."),
                                                  FConsoleCommandDelegate::CreateStatic(&OpenWindow));
}

void FFXNewRoomLevelCommand::Unregister()
{
    OpenCommand.Reset();
    UToolMenus::UnRegisterStartupCallback(StartupHandle);
    if (UToolMenus* Menus = UToolMenus::TryGet()) Menus->UnregisterOwner(MenuOwner);
}

#endif
