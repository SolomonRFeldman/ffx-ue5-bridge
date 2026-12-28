#include "GameState/FFXMenuSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXMenuSubsystem)

void UFFXMenuSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Record = MakePimpl<TFFXStateView<FFFXMenuRecord, FFFXMenuRecord>>();
    Record->Open(TEXT("menus"), Channels.ReceiveState<FFFXMenuRecord>(TEXT("ffx.menu")), [](const FFFXMenuRecord& Sent) { return Sent; });
}

bool UFFXMenuSubsystem::IsOpen(EFFXMenu Menu) const { return GetOpenMenus().Contains(Menu); }
const TArray<EFFXMenu>& UFFXMenuSubsystem::GetOpenMenus() const { return Record->Get().Open; }
const FFFXMenuList& UFFXMenuSubsystem::GetList() const { return Record->Get().List; }
bool UFFXMenuSubsystem::IsHudShown() const { return Record->Get().bHudShown; }

void UFFXMenuSubsystem::RaiseEvents()
{
    // Bot: A copy, as a handler may ask for the state anew.
    const FFFXMenuRecord Now = Record->Get();
    FFFXMenuRecord Before;
    Before.bHudShown = Now.bHudShown;
    if (Told) Before = MoveTemp(*Told);
    Told = Now;

    for (const EFFXMenu Menu : Before.Open)
    {
        if (!Now.Open.Contains(Menu)) OnClosed.Broadcast(Menu);
    }
    for (const EFFXMenu Menu : Now.Open)
    {
        if (!Before.Open.Contains(Menu)) OnOpened.Broadcast(Menu);
    }
    if (!(Now.List == Before.List)) OnCursorMoved.Broadcast(Now.List);
    if (Now.bHudShown != Before.bHudShown) OnHudShownChanged.Broadcast(Now.bHudShown);
}

FString UFFXMenuSubsystem::Describe() const
{
    return FFXStateText::Of(Record->Get());
}
