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
    const FName NewRoomLevelMenuOwner(TEXT("FFXNewRoomLevel"));
    const FText NewRoomLevelLabel = INVTEXT("New FFX Room Level");
    const FText NewRoomLevelTooltip = INVTEXT("Make a room level for any FFX room in a mod, and open it.");

    FDelegateHandle NewRoomLevelStartupHandle;
    TUniquePtr<FAutoConsoleCommand> OpenNewRoomLevelCommand;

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
            .Title(NewRoomLevelLabel)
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
        const FToolMenuOwnerScoped OwnerScoped(NewRoomLevelMenuOwner);
        const FSlateIcon Icon(FAppStyle::GetAppStyleSetName(), "Icons.Plus");

        UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User");
        Toolbar->FindOrAddSection("FFXBridge").AddEntry(FToolMenuEntry::InitToolBarButton(
            "NewFFXRoomLevel", FUIAction(FExecuteAction::CreateStatic(&OpenWindow)), NewRoomLevelLabel, NewRoomLevelTooltip, Icon));

        UToolMenu* Tools = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
        Tools->FindOrAddSection("FFXBridge", INVTEXT("FFX Bridge")).AddMenuEntry(
            "NewFFXRoomLevel", NewRoomLevelLabel, NewRoomLevelTooltip, Icon, FUIAction(FExecuteAction::CreateStatic(&OpenWindow)));
    }
}

void FFXNewRoomLevelCommand::Register()
{
    NewRoomLevelStartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterMenus));
    OpenNewRoomLevelCommand = MakeUnique<FAutoConsoleCommand>(TEXT("ffx.NewRoomLevel"), TEXT("Opens the New FFX Room Level window."),
                                                  FConsoleCommandDelegate::CreateStatic(&OpenWindow));
}

void FFXNewRoomLevelCommand::Unregister()
{
    OpenNewRoomLevelCommand.Reset();
    UToolMenus::UnRegisterStartupCallback(NewRoomLevelStartupHandle);
    if (UToolMenus* Menus = UToolMenus::TryGet()) Menus->UnregisterOwner(NewRoomLevelMenuOwner);
}

#endif
