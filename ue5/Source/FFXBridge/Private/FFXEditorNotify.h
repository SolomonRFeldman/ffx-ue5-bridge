#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Framework/Notifications/NotificationManager.h"
#include "Widgets/Notifications/SNotificationList.h"

// Bot: The one editor toast the plugin's authoring actions share.
namespace FFXEditorNotify
{
    inline void Show(const FString& Message, bool bSuccess)
    {
        FNotificationInfo Info(FText::FromString(Message));
        Info.ExpireDuration = 6.0f;

        if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
        {
            Item->SetCompletionState(bSuccess ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
        }
    }
}

#endif
