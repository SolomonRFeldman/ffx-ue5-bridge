#pragma once

#include "Channels/FFXChannelEndpoints.h"
#include "Channels/FFXIncomingChannel.h"
#include "Channels/FFXOutgoingChannel.h"

// Bot: Every channel of one play session, as the mod's Ue5Channels.cs keeps FFX's.
class FFFXChannels
{
public:
    // Bot: Each gives the channel open already, when it is the same, and a receiver what FFX has sent by now. With an error in the log, one that does nothing when it
    // can't be opened.
    TSharedRef<FFFXOutgoingState>  SendState(const FString& Name, const UScriptStruct& Struct);
    TSharedRef<FFFXOutgoingEvents> SendEvents(const FString& Name, const UScriptStruct& Struct);
    TSharedRef<FFFXOutgoingStore>  SendStore(const FString& Name, const UScriptStruct& Struct);
    TSharedRef<FFFXIncomingState>  ReceiveState(const FString& Name, const UScriptStruct& Struct);
    TSharedRef<FFFXIncomingEvents> ReceiveEvents(const FString& Name, const UScriptStruct& Struct);
    TSharedRef<FFFXIncomingStore>  ReceiveStore(const FString& Name, const UScriptStruct& Struct);

    // Bot: A frame starts; FFX's step is in; FFX is about to be released. BeginFrame is true when FFX started or stopped.
    bool BeginFrame();
    void ReceiveFromFfx();
    void SendToFfx();

    // Bot: Null when UE5 sends no such channel.
    TSharedPtr<FFFXOutgoingChannel> FindSender(const FString& Name, EFFXChannelKind Kind) const;
    TArray<FString> GetStoredKeys(const FString& Name) const;

    uint32 GetFfxSession() const { return Ffx->GetSession(); }
    uint32 GetOwnSession() const { return Ue5.GetSession(); }

private:
    template <typename TChannel, typename... TArgs>
    TSharedRef<TChannel> Send(const FString& Name, EFFXChannelKind Kind, const UScriptStruct& Struct, TArgs&&... Args);
    template <typename TChannel, typename... TArgs>
    TSharedRef<TChannel> Receive(const FString& Name, EFFXChannelKind Kind, const UScriptStruct& Struct, TArgs&&... Args);

    void RefreshIncoming();
    void Refresh(FFFXIncomingChannel& Channel);

    FFFXOwnEndpoint Ue5;
    TSharedRef<FFFXRemoteEndpoint> Ffx = MakeShared<FFFXRemoteEndpoint>();
    TArray<TSharedRef<FFFXOutgoingChannel>> Outgoing;
    TArray<TSharedRef<FFFXIncomingChannel>> Incoming;
    TSet<FString, FLocKeySetFuncs> Failing;

    // Bot: The number of the send that came in this frame, if one did.
    TOptional<uint32> LastSend;
};
