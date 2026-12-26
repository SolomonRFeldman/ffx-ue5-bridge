#include "Channels/FFXEditorChannels.h"

#if WITH_EDITOR

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Sync/FFXBootHold.h"

TSharedRef<FFFXEditorChannels> FFFXEditorChannels::Share()
{
    static TWeakPtr<FFFXEditorChannels> Shared;
    if (const TSharedPtr<FFFXEditorChannels> Existing = Shared.Pin()) return Existing.ToSharedRef();

    const TSharedRef<FFFXEditorChannels> Made = MakeShared<FFFXEditorChannels>();
    Shared = Made;
    return Made;
}

void FFFXEditorChannels::Refresh()
{
    FFXBootHold::Release();
    if (FindPlaying())
    {
        Own.Reset();
        return;
    }

    if (!Own) Own = MakeUnique<FFFXChannels>();
    Own->FollowSession();
    Own->RefreshIncoming();
}

UFFXChannelSubsystem* FFFXEditorChannels::FindPlaying()
{
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        UFFXChannelSubsystem* Channels = Context.World() ? Context.World()->GetSubsystem<UFFXChannelSubsystem>() : nullptr;
        if (Channels && Channels->HasBridge()) return Channels;
    }
    return nullptr;
}

bool FFFXEditorChannels::SendOwn(const FString& Name, const UScriptStruct& Struct, const void* Message)
{
    FFFXOutgoingChannel* Channel = Own && Own->Ffx.GetSession() != 0 ? Own->Outgoing(Name, EFFXChannelKind::Messages, Struct) : nullptr;
    if (!Channel) return false;

    Channel->Add(Message);
    Own->Flush();
    return true;
}

bool FFFXEditorChannels::ReadOwn(const FString& Name, const UScriptStruct& Struct, void* Out)
{
    FFFXIncomingChannel* Channel = Own ? Own->Incoming(Name) : nullptr;
    return Channel && Channel->ReadState(Struct, Out);
}

#endif
