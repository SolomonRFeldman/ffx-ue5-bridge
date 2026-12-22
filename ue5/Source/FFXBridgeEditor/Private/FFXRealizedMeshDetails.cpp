#include "FFXRealizedMeshDetails.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "FFXMaterialSlotLibrary.h"
#include "Framework/Notifications/NotificationManager.h"
#include "IPropertyUtilities.h"
#include "Realization/FFXRealizedMeshComponent.h"
#include "ScopedTransaction.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Notifications/SNotificationList.h"

namespace
{
    void ShowProblems(const TArray<FString>& Problems)
    {
        for (const FString& Problem : Problems) UE_LOG(LogTemp, Error, TEXT("FFXBridge: [slots] %s"), *Problem);
        if (Problems.IsEmpty()) return;

        const FString More = Problems.Num() > 1 ? FString::Printf(TEXT(" (+%d more in the Output Log)"), Problems.Num() - 1) : FString();
        FNotificationInfo Info(FText::FromString(Problems[0] + More));
        Info.ExpireDuration = 6.0f;
        if (const TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info)) Item->SetCompletionState(SNotificationItem::CS_Fail);
    }

    void Pull(const TArray<TWeakObjectPtr<UFFXRealizedMeshComponent>>& Components)
    {
        const FScopedTransaction Transaction(INVTEXT("Pull FFX Slots"));
        TArray<FString> Problems;
        for (const TWeakObjectPtr<UFFXRealizedMeshComponent>& Component : Components) Problems.Append(UFFXMaterialSlotLibrary::PullSlots(Component.Get()));
        ShowProblems(Problems);
    }
}

TSharedRef<IDetailCustomization> FFXRealizedMeshDetails::Make()
{
    return MakeShared<FFXRealizedMeshDetails>();
}

void FFXRealizedMeshDetails::CustomizeDetails(IDetailLayoutBuilder& Details)
{
    const TArray<TWeakObjectPtr<UFFXRealizedMeshComponent>> Components = Details.GetObjectsOfTypeBeingCustomized<UFFXRealizedMeshComponent>();
    const TWeakPtr<IPropertyUtilities> Utilities = Details.GetPropertyUtilities();

    Details.EditCategory(TEXT("FFX")).AddCustomRow(INVTEXT("Pull Slots")).ValueContent()
    [
        SNew(SButton)
        .Text(INVTEXT("Pull Slots"))
        .ToolTipText(INVTEXT("Lists the parts of every model the FFX Stand-In claims, from the last Dump FFX. Slots with a material are kept."))
        .OnClicked_Lambda([Components, Utilities]
        {
            Pull(Components);
            if (const TSharedPtr<IPropertyUtilities> Panel = Utilities.Pin()) Panel->RequestForceRefresh();
            return FReply::Handled();
        })
    ];
}
