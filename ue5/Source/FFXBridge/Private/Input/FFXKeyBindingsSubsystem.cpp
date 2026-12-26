#include "Input/FFXKeyBindingsSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "Engine/World.h"
#include "Settings/FFXGameUserSettings.h"

namespace
{
    const TCHAR* const KeyBindingsChannelName = TEXT("ffx.key-bindings");
}

bool UFFXKeyBindingsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXKeyBindingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Sender = Channels.SendState<FFFXKeyBindings>(KeyBindingsChannelName);
    Receiver = Channels.ReceiveState<FFFXKeyBindingRows>(KeyBindingsChannelName);
    Receiver.Changed().AddUObject(this, &UFFXKeyBindingsSubsystem::TakeRows);
}

void UFFXKeyBindingsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    Apply();
}

void UFFXKeyBindingsSubsystem::Apply()
{
    const UFFXGameUserSettings* UserSettings = UFFXGameUserSettings::GetFFXGameUserSettings();
    if (!UserSettings) return;

    FFFXKeyBindings Set;
    for (const TPair<int32, int32>& Each : UserSettings->GetFFXKeyBindings()) Set.Bindings.Add({ Each.Key, Each.Value });
    Sender.Set(Set);
}

void UFFXKeyBindingsSubsystem::TakeRows()
{
    FFFXKeyBindingRows Sent;
    if (!Receiver.TryGet(Sent)) return;

    Rows = MoveTemp(Sent.Rows);
    OnRowsArrived.Broadcast();
}
