#include "Channels/FFXChannels.h"

#include "Channels/FFXMirrorStoreReader.h"
#include "Channels/Format/FFXValueShape.h"

namespace
{
    bool IsNameValid(const FString& Name)
    {
        int32 Dot = INDEX_NONE;
        if (Name.FindChar(TEXT('.'), Dot) && Dot > 0 && Dot < Name.Len() - 1 && !Name.Contains(TEXT("\\"))) return true;

        UE_LOG(LogTemp, Error, TEXT("[channels] '%s' isn't a channel name; start it with the mod's id, as in blitz-hud.match"), *Name);
        return false;
    }
}

template <typename TChannel, typename... TArgs>
TSharedRef<TChannel> FFFXChannels::Send(const FString& Name, EFFXChannelKind Kind, const UScriptStruct& Struct, TArgs&&... Args)
{
    const TSharedRef<FFFXOutgoingChannel>* Known = Outgoing.FindByPredicate([&](const TSharedRef<FFFXOutgoingChannel>& Each) { return Each->IsNamed(Name) && Each->Sends(Kind, Struct); });
    if (Known) return StaticCastSharedRef<TChannel>(*Known);

    // Bot: One that can't be opened is kept too, so a Blueprint asking each frame logs it once.
    const bool bTaken = Outgoing.ContainsByPredicate([&Name](const TSharedRef<FFFXOutgoingChannel>& Each) { return Each->IsNamed(Name) && Each->IsOpen(); });
    const TSharedRef<TChannel> Channel = MakeShared<TChannel>(Name, Struct, Forward<TArgs>(Args)...);
    Outgoing.Add(Channel);
    if (bTaken)
    {
        UE_LOG(LogTemp, Error, TEXT("[channels] '%s' already sends something else, so it can't send %s; give one of them another name"), *Name, *Struct.GetStructCPPName());
        return Channel;
    }
    if (!IsNameValid(Name)) return Channel;

    FString Error;
    const TSharedPtr<const FFFXValueShape> Shape = FFFXValueShape::Of(Struct, Error);
    if (!Shape)
    {
        UE_LOG(LogTemp, Error, TEXT("[channels] '%s' can't send %s: %s"), *Name, *Struct.GetStructCPPName(), *Error);
        return Channel;
    }
    Channel->Open(Ue5.GetSession(), *Shape);
    return Channel;
}

template <typename TChannel, typename... TArgs>
TSharedRef<TChannel> FFFXChannels::Receive(const FString& Name, EFFXChannelKind Kind, const UScriptStruct& Struct, TArgs&&... Args)
{
    const TSharedRef<FFFXIncomingChannel>* Known = Incoming.FindByPredicate([&](const TSharedRef<FFFXIncomingChannel>& Each) { return Each->Receives(Name, Kind, Struct); });
    if (Known) return StaticCastSharedRef<TChannel>(*Known);

    // Bot: One with a wrong name is kept too, so a Blueprint asking each frame logs it once; it never finds a sender.
    IsNameValid(Name);
    const TSharedRef<TChannel> Channel = MakeShared<TChannel>(Name, Struct, Forward<TArgs>(Args)...);
    Incoming.Add(Channel);
    return Channel;
}

TSharedRef<FFFXOutgoingState> FFFXChannels::SendState(const FString& Name, const UScriptStruct& Struct)
{
    return Send<FFFXOutgoingState>(Name, EFFXChannelKind::State, Struct);
}

TSharedRef<FFFXOutgoingEvents> FFFXChannels::SendEvents(const FString& Name, const UScriptStruct& Struct)
{
    return Send<FFFXOutgoingEvents>(Name, EFFXChannelKind::Event, Struct, Ffx);
}

TSharedRef<FFFXOutgoingStore> FFFXChannels::SendStore(const FString& Name, const UScriptStruct& Struct)
{
    return Send<FFFXOutgoingStore>(Name, EFFXChannelKind::Store, Struct);
}

TSharedRef<FFFXIncomingState> FFFXChannels::ReceiveState(const FString& Name, const UScriptStruct& Struct)
{
    return Receive<FFFXIncomingState>(Name, EFFXChannelKind::State, Struct);
}

TSharedRef<FFFXIncomingEvents> FFFXChannels::ReceiveEvents(const FString& Name, const UScriptStruct& Struct)
{
    return Receive<FFFXIncomingEvents>(Name, EFFXChannelKind::Event, Struct, Ue5.GetSession());
}

TSharedRef<FFFXIncomingStore> FFFXChannels::ReceiveStore(const FString& Name, const UScriptStruct& Struct)
{
    return Receive<FFFXIncomingStore>(Name, EFFXChannelKind::Store, Struct);
}

TSharedPtr<FFFXOutgoingChannel> FFFXChannels::FindSender(const FString& Name, EFFXChannelKind Kind) const
{
    const TSharedRef<FFFXOutgoingChannel>* Known = Outgoing.FindByPredicate([&](const TSharedRef<FFFXOutgoingChannel>& Each) { return Each->IsNamed(Name) && Each->GetKind() == Kind && Each->IsOpen(); });
    return Known ? TSharedPtr<FFFXOutgoingChannel>(*Known) : nullptr;
}

TArray<FString> FFFXChannels::GetStoredKeys(const FString& Name) const
{
    const TSharedRef<FFFXIncomingChannel>* Known = Incoming.FindByPredicate([&Name](const TSharedRef<FFFXIncomingChannel>& Each) { return Each->IsStoreNamed(Name) && !Each->IsNew(); });
    if (Known) return StaticCastSharedRef<FFFXIncomingStore>(*Known)->GetKeys();
    if (Ffx->GetSession() == 0) return {};

    FFFXMirrorStoreReader Store(FFXChannelLayout::StoreName(Ffx->GetSession(), Name));
    Store.Refresh();
    return Store.GetKeys();
}

void FFFXChannels::BeginFrame()
{
    for (const TSharedRef<FFFXIncomingChannel>& Channel : Incoming) Channel->EndFrame();
    LastSend.Reset();
    Ffx->Follow();

    // Bot: FFX's updates stop while it is paused, so a channel opened then is read here.
    RefreshIncoming(true);
}

void FFFXChannels::ReceiveFromFfx()
{
    LastSend = Ffx->GetLastSend();
    RefreshIncoming(false);
}

void FFFXChannels::RefreshIncoming(bool bOnlyNew)
{
    for (int32 Index = 0; Index < Incoming.Num(); ++Index)
    {
        const TSharedRef<FFFXIncomingChannel> Channel = Incoming[Index];
        Channel->Follow(Ffx->GetSession());
        if (!bOnlyNew || Channel->IsNew()) Channel->Refresh(Ffx->GetRevision(), LastSend);
    }
}

void FFFXChannels::Catch(FFFXIncomingChannel& Channel)
{
    if (!Channel.IsNew()) return;

    Channel.Follow(Ffx->GetSession());
    Channel.Refresh(Ffx->GetRevision(), LastSend);
}

void FFFXChannels::SendToFfx()
{
    const uint32 Send = Ue5.BeginSend();
    for (const TSharedRef<FFFXOutgoingChannel>& Channel : Outgoing)
    {
        if (!Channel->IsOpen()) continue;
        if (Channel->Flush(Ue5, Send))
        {
            Failing.Remove(Channel->Name);
            continue;
        }

        bool bKnown = false;
        Failing.Add(Channel->Name, &bKnown);
        if (!bKnown) UE_LOG(LogTemp, Error, TEXT("[channels] couldn't send '%s', trying again each update: no room for its shared memory"), *Channel->Name);
    }
}
