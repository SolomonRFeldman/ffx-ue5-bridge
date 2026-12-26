#include "Channels/FFXChannels.h"

bool FFFXChannels::IsNameValid(const FString& Name)
{
    int32 Dot = INDEX_NONE;
    if (Name.FindChar(TEXT('.'), Dot) && Dot > 0 && Dot < Name.Len() - 1 && !Name.Contains(TEXT("\\"))) return true;

    bool bKnown = false;
    InvalidNames.Add(Name, &bKnown);
    if (!bKnown) UE_LOG(LogTemp, Error, TEXT("[channels] '%s' isn't a channel name; start it with the mod's id, as in blitz-hud.match"), *Name);
    return false;
}

FFFXIncomingChannel* FFFXChannels::Incoming(const FString& Name)
{
    if (Ffx.GetSession() == 0 || !IsNameValid(Name)) return nullptr;

    FIncoming* Known = IncomingChannels.Find(Name);
    if (!Known)
    {
        Known = &IncomingChannels.Add(Name);
        Known->Channel = MakeUnique<FFFXIncomingChannel>(Name, Ffx.GetSession());
        Refresh(*Known);
    }
    return Known->bSent ? Known->Channel.Get() : nullptr;
}

FFFXOutgoingChannel* FFFXChannels::Outgoing(const FString& Name, EFFXChannelKind Kind, const UScriptStruct& Struct)
{
    if (!IsNameValid(Name)) return nullptr;

    if (const TUniquePtr<FFFXOutgoingChannel>* Known = OutgoingChannels.Find(Name))
    {
        return *Known && (*Known)->Accepts(Kind, Struct) ? Known->Get() : nullptr;
    }
    return OutgoingChannels.Add(Name, FFFXOutgoingChannel::Open(Ue5, Name, Kind, Struct)).Get();
}

FFFXOutgoingChannel* FFFXChannels::FindOutgoing(const FString& Name)
{
    const TUniquePtr<FFFXOutgoingChannel>* Known = OutgoingChannels.Find(Name);
    return Known ? Known->Get() : nullptr;
}

void FFFXChannels::FollowSession()
{
    if (!Ffx.Follow()) return;

    IncomingChannels.Reset();
    for (const TPair<FString, TUniquePtr<FFFXOutgoingChannel>>& Outgoing : OutgoingChannels)
    {
        if (Outgoing.Value) Outgoing.Value->DropMessages();
    }
}

void FFFXChannels::RefreshIncoming()
{
    for (TPair<FString, FIncoming>& Incoming : IncomingChannels) Refresh(Incoming.Value);
}

void FFFXChannels::Refresh(FIncoming& Incoming)
{
    if (!Incoming.Channel->IsOpen() && Incoming.LookedAtRevision == Ffx.GetRevision()) return;

    Incoming.LookedAtRevision = Ffx.GetRevision();
    Incoming.bSent = Incoming.Channel->Refresh();
}

void FFFXChannels::Flush()
{
    for (const TPair<FString, TUniquePtr<FFFXOutgoingChannel>>& Outgoing : OutgoingChannels)
    {
        if (Outgoing.Value) Outgoing.Value->Flush(Ffx.GetSession());
    }
}
