#pragma once

#include "Channels/FFXChannelEndpoints.h"
#include "Channels/FFXIncomingChannel.h"
#include "Channels/FFXOutgoingChannel.h"
#include "Internationalization/LocKeyFuncs.h"

// Bot: Every channel of one play session: those UE5 has asked FFX for, and those it sends.
struct FFFXChannels
{
    // Bot: False, with one error in the log, for a name without a mod's id before it.
    bool IsNameValid(const FString& Name);

    // Bot: Opened when first asked for; null while FFX doesn't send it.
    FFFXIncomingChannel* Incoming(const FString& Name);
    FFFXOutgoingChannel* Outgoing(const FString& Name, EFFXChannelKind Kind, const UScriptStruct& Struct);
    FFFXOutgoingChannel* FindOutgoing(const FString& Name);

    void FollowSession();
    void RefreshIncoming();
    void Flush();

    // Bot: The FFX update that came in this frame, if one did.
    TOptional<uint32> Update;

    FFFXRemoteEndpoint Ffx;

private:
    struct FIncoming
    {
        TUniquePtr<FFFXIncomingChannel> Channel;
        bool bSent = false;
        // Bot: FFX's channel count when this one was last looked for.
        uint32 LookedAtRevision = MAX_uint32;
    };

    void Refresh(FIncoming& Incoming);

    // Bot: By case, as the mod and shared memory names are.
    template <typename T>
    using TByName = TMap<FString, T, FDefaultSetAllocator, FLocKeyMapFuncs<T>>;

    FFFXOwnEndpoint Ue5;
    TByName<FIncoming> IncomingChannels;
    TByName<TUniquePtr<FFFXOutgoingChannel>> OutgoingChannels;
    TSet<FString> InvalidNames;
};
