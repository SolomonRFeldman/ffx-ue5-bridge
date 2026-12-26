#include "CharacterSource/FFXSourceDumpButton.h"

#if WITH_EDITOR

#include "CharacterSource/FFXSourceDumpClient.h"
#include "HAL/IConsoleManager.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "Widgets/Notifications/SNotificationList.h"

namespace
{
    const FName SourceDumpButtonOwnerName(TEXT("FFXSourceDump"));

    TUniquePtr<FFXSourceDumpClient> SourceDumpClient;
    FDelegateHandle SourceDumpButtonStartupHandle;

    FText DescribeProgress(const FFXSourceDumpClient::FProgress& Progress)
    {
        return FText::FromString(FString::Printf(TEXT("Dumping FFX: %d / %d files"), Progress.Done, Progress.Total));
    }

    void OnDumpClicked()
    {
        FNotificationInfo Info(INVTEXT("Asking FFX to dump..."));
        Info.bFireAndForget = false;
        Info.ExpireDuration = 8.0f;

        TSharedPtr<SNotificationItem> Toast = FSlateNotificationManager::Get().AddNotification(Info);
        if (Toast) Toast->SetCompletionState(SNotificationItem::CS_Pending);

        SourceDumpClient->Request(
            [Toast](const FFXSourceDumpClient::FProgress& Progress)
            {
                if (Toast) Toast->SetText(DescribeProgress(Progress));
            },
            [Toast](FFXSourceDumpClient::EResult Result, const FFXSourceDumpClient::FProgress& Progress)
            {
                const bool bSuccess = Result == FFXSourceDumpClient::EResult::Success;
                const FString Message = !bSuccess
                    ? FString::Printf(TEXT("Dump failed: %s"), FFXSourceDumpClient::ResultToString(Result))
                    : Progress.Errors > 0
                    ? FString::Printf(TEXT("Dump done with %d errors; see FfxUe5.DevDumpModule.log."), Progress.Errors)
                    : FString::Printf(TEXT("Dump done: %d animations, %d skeletons, and the effect catalog."), Progress.Clips, Progress.Skeletons);

                UE_LOG(LogTemp, Display, TEXT("[ffx-source] %s"), *Message);
                if (!Toast) return;

                Toast->SetText(FText::FromString(Message));
                Toast->SetCompletionState(bSuccess && Progress.Errors == 0 ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
                Toast->ExpireAndFadeout();
            });
    }
}

void FFXSourceDumpButton::Register()
{
    SourceDumpClient = MakeUnique<FFXSourceDumpClient>();

    static FAutoConsoleCommand DumpCommand(
        TEXT("ffx.Dump"),
        TEXT("Dump FFX: asks the running game for its models, animations and effect catalogs, as the toolbar button does."),
        FConsoleCommandDelegate::CreateStatic(&OnDumpClicked));

    SourceDumpButtonStartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateLambda([]()
    {
        const FToolMenuOwnerScoped OwnerScoped(SourceDumpButtonOwnerName);

        UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User");
        FToolMenuSection& Section = Toolbar->FindOrAddSection("FFXBridge");

        Section.AddEntry(FToolMenuEntry::InitToolBarButton(
            "DumpFFXSource",
            FUIAction(FExecuteAction::CreateStatic(&OnDumpClicked)),
            INVTEXT("Dump FFX"),
            INVTEXT("Saves from the running game every FFX model's mesh, skeleton and animations, so they can be mounted, and the battle effect, spell and field effect catalogs the FFX Effects tab lists."),
            FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Download")));
    }));
}

void FFXSourceDumpButton::Unregister()
{
    UToolMenus::UnRegisterStartupCallback(SourceDumpButtonStartupHandle);

    if (UToolMenus* Menus = UToolMenus::TryGet())
    {
        Menus->UnregisterOwner(SourceDumpButtonOwnerName);
    }

    SourceDumpClient.Reset();
}

#endif
