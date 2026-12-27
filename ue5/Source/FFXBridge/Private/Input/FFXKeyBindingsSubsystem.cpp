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
    GetWorld()->GetSubsystem<UFFXChannelSubsystem>()->SetState(KeyBindingsChannelName, Set);
}

void UFFXKeyBindingsSubsystem::Tick(float DeltaTime)
{
    FFFXKeyBindingRows Sent;
    if (!GetWorld()->GetSubsystem<UFFXChannelSubsystem>()->GetState(KeyBindingsChannelName, Sent)) return;

    Rows = MoveTemp(Sent.Rows);
    OnRowsArrived.Broadcast();
}

TStatId UFFXKeyBindingsSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXKeyBindingsSubsystem, STATGROUP_Tickables);
}
