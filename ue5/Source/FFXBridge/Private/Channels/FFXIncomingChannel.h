#pragma once

#include "Channels/FFXChannelHandles.h"
#include "Channels/FFXChannelSectionReader.h"
#include "Internationalization/LocKeyFuncs.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/StructOnScope.h"

class FFFXMirrorStoreReader;
class FFFXValueDecoder;

// Bot: One channel FFX sends, followed from one run of FFX to the next. Game thread only.
class FFFXIncomingChannel
{
public:
    FFFXIncomingChannel(const FString& InName, EFFXChannelKind InKind, const UScriptStruct& InStruct);
    virtual ~FFFXIncomingChannel();

    bool IsStoreNamed(const FString& InName) const { return Kind == EFFXChannelKind::Store && Name.Equals(InName, ESearchCase::CaseSensitive); }
    bool Receives(const FString& InName, EFFXChannelKind InKind, const UScriptStruct& InStruct) const;

    void Follow(uint32 InSender);

    // Bot: Takes what was sent since, for Raise to hand on. Revision counts the channels its sender has opened. LastSend is unset between FFX's
    // updates, when no event is new.
    void Refresh(uint32 Revision, TOptional<uint32> LastSend);

    // Bot: Tells the handlers what changed since the last call.
    virtual void Raise() = 0;

    // Bot: A new frame starts, and what came in the last one is over.
    virtual void EndFrame() {}

    const FString Name;

protected:
    // Bot: False, with OutError, when what was sent can't be read.
    virtual bool Receive(FFFXChannelSectionReader& Section, TOptional<uint32> LastSend, FString& OutError) = 0;
    virtual void Forget() = 0;

    void Report(const FString& Problem) const;

    const EFFXChannelKind Kind;
    const TStrongObjectPtr<const UScriptStruct> Struct;
    TSharedPtr<const FFFXValueDecoder> Decoder;

    // Bot: The session of the game that sends it, 0 while none does.
    uint32 Sender = 0;

private:
    // Bot: False, with OutError, when what it holds doesn't fill the struct.
    bool Match(const FFFXChannelSectionReader& From, FString& OutError);
    void Refuse(const FString& Reason);
    void ReportMissing();

    TUniquePtr<FFFXChannelSectionReader> Section;
    uint32 LookedAtRevision = 0;
    int32 UpdatesMissed = 0;
    bool bRefused = false;
};

class FFFXIncomingState : public FFFXIncomingChannel, public IFFXStateReceiver
{
public:
    FFFXIncomingState(const FString& InName, const UScriptStruct& InStruct);

    virtual bool TryGet(void* Out) const override;
    virtual uint32 GetChangeCount() const override { return ChangeCount; }
    virtual FDelegateHandle Subscribe(const UObject* Owner, TFunction<void()> Handler) override;
    virtual void Unsubscribe(FDelegateHandle Handle) override { Handlers.Remove(Handle); }
    virtual void Raise() override;

protected:
    virtual bool Receive(FFFXChannelSectionReader& From, TOptional<uint32> LastSend, FString& OutError) override;
    virtual void Forget() override;

private:
    FFFXSentValue Sent;
    FStructOnScope Latest;
    bool bHasLatest = false;
    bool bChanged = false;
    uint32 ChangeCount = 0;
    FSimpleMulticastDelegate Handlers;
};

class FFFXIncomingEvents : public FFFXIncomingChannel, public IFFXEventReceiver
{
public:
    FFFXIncomingEvents(const FString& InName, const UScriptStruct& InStruct, uint32 InOwnSession);

    virtual ~FFFXIncomingEvents() override;

    virtual FDelegateHandle Subscribe(const UObject* Owner, TFunction<void(const void*)> Handler) override { return Handlers.AddWeakLambda(Owner, MoveTemp(Handler)); }
    virtual void Unsubscribe(FDelegateHandle Handle) override { Handlers.Remove(Handle); }
    virtual void Raise() override;

    // Bot: Those of this frame, for Blueprint: their memory, one struct after another.
    TConstArrayView<uint8> GetCurrent() const { return MakeArrayView(Events.GetData(), Events.Num()); }
    int32 GetCurrentCount() const { return Count; }
    virtual void EndFrame() override { Resize(0); }

protected:
    virtual bool Receive(FFFXChannelSectionReader& From, TOptional<uint32> LastSend, FString& OutError) override;
    virtual void Forget() override { Resize(0); }

private:
    void Resize(int32 NewCount);

    const uint32 OwnSession;
    FFFXSentValue Sent;
    TArray<uint8, TAlignedHeapAllocator<16>> Events;
    int32 Count = 0;
    bool bRaised = true;
    TMulticastDelegate<void(const void* /*Event*/)> Handlers;
};

class FFFXIncomingStore : public FFFXIncomingChannel, public IFFXStoreReceiver
{
public:
    FFFXIncomingStore(const FString& InName, const UScriptStruct& InStruct);
    virtual ~FFFXIncomingStore() override;

    virtual TArray<FString> GetKeys() const override;
    virtual bool TryGet(const FString& Key, void* Out) const override;
    virtual FDelegateHandle Subscribe(const UObject* Owner, TFunction<void(const FString&)> Handler) override;
    virtual void Unsubscribe(FDelegateHandle Handle) override { Handlers.Remove(Handle); }
    virtual void Raise() override;

protected:
    virtual bool Receive(FFFXChannelSectionReader& From, TOptional<uint32> LastSend, FString& OutError) override;
    virtual void Forget() override;

private:
    TUniquePtr<FFFXMirrorStoreReader> Store;
    TSet<FString, FLocKeySetFuncs> ChangedKeys;
    mutable TSet<FString, FLocKeySetFuncs> Unreadable;
    TMulticastDelegate<void(const FString& /*Key*/)> Handlers;
};
