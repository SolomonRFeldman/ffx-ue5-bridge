#include "Channels/FFXChannels.h"

#include "Channels/FFXChannelLog.h"
#include "Channels/FFXMirrorStoreReader.h"
#include "Channels/Format/FFXValueShape.h"

namespace
{
    bool IsNameValid(const FString& Name)
    {
        int32 Dot = INDEX_NONE;
        if (Name.FindChar(TEXT('.'), Dot) && Dot > 0 && Dot < Name.Len() - 1 && !Name.Contains(TEXT("\\"))) return true;

        FFXChannelLog::Get().Error(FString::Printf(TEXT("'%s' isn't a channel name; start it with the mod's id, as in blitz-hud.match"), *Name));
        return false;
    }

    // Bot: The bridge's names carry its own structs alone, so a mod can't take one over.
    bool IsNameFree(const FString& Name, const UScriptStruct& Struct)
    {
        if (!Name.StartsWith(TEXT("ffx.")) || Struct.GetPackage()->GetFName() == TEXT("/Script/FFXBridge")) return true;

        FFXChannelLog::Get().Error(FString::Printf(TEXT("%s can't be sent as '%s': names starting with ffx. are the bridge's; start it with the mod's id"), *Struct.GetPathName(), *Name));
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
    if (!IsNameValid(Name) || !IsNameFree(Name, Struct)) return Channel;

    if (bTaken)
    {
        FFXChannelLog::Get().Error(FString::Printf(TEXT("'%s' already sends something else, so it can't send %s; give one of them another name"), *Name, *Struct.GetPathName()));
        return Channel;
    }

    FString Error;
    const TSharedPtr<const FFFXValueShape> Shape = FFFXValueShape::Of(Struct, Error);
    if (!Shape)
    {
        FFXChannelLog::Get().Error(FString::Printf(TEXT("'%s' can't send %s: %s"), *Name, *Struct.GetPathName(), *Error));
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
    Refresh(*Channel);
    Channel->Raise();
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
    const TSharedRef<FFFXIncomingChannel>* Known = Incoming.FindByPredicate([&Name](const TSharedRef<FFFXIncomingChannel>& Each) { return Each->IsStoreNamed(Name); });
    if (Known) return StaticCastSharedRef<FFFXIncomingStore>(*Known)->GetKeys();
    if (Ffx->GetSession() == 0) return {};

    FFFXMirrorStoreReader Store(FFXChannelLayout::StoreName(Ffx->GetSession(), Name));
    Store.Refresh();
    return Store.GetKeys();
}

bool FFFXChannels::BeginFrame()
{
    for (const TSharedRef<FFFXIncomingChannel>& Channel : Incoming) Channel->EndFrame();
    LastSend.Reset();
    if (!Ffx->Follow()) return false;

    // Bot: What the last FFX held is gone before the next one's first step.
    RefreshIncoming();
    return true;
}

void FFFXChannels::ReceiveFromFfx()
{
    LastSend = Ffx->GetLastSend();
    RefreshIncoming();
}

void FFFXChannels::RefreshIncoming()
{
    for (const TSharedRef<FFFXIncomingChannel>& Channel : Incoming) Refresh(*Channel);

    // Bot: Once all are read, so a handler finds every channel at the same update. By index, as one may open a channel.
    for (int32 Index = 0; Index < Incoming.Num(); ++Index) TSharedRef<FFFXIncomingChannel>(Incoming[Index])->Raise();
}

void FFFXChannels::Refresh(FFFXIncomingChannel& Channel)
{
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
        if (!bKnown) FFXChannelLog::Get().Error(FString::Printf(TEXT("couldn't send '%s', trying again each update: no room for its shared memory"), *Channel->Name));
    }
}
