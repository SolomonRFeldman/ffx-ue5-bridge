#pragma once

#include "Channels/FFXChannelHandles.h"
#include "Channels/FFXChannelSectionWriter.h"
#include "Hash/Blake3.h"
#include "Internationalization/LocKeyFuncs.h"
#include "UObject/StrongObjectPtr.h"

class FFFXMirrorStoreWriter;
class FFFXOwnEndpoint;
class FFFXRemoteEndpoint;

// Bot: One channel UE5 sends. What it is given waits until Flush.
class FFFXOutgoingChannel
{
public:
    FFFXOutgoingChannel(const FString& InName, EFFXChannelKind InKind, const UScriptStruct& InStruct) : Name(InName), Kind(InKind), Struct(&InStruct) {}
    virtual ~FFFXOutgoingChannel() = default;

    bool IsNamed(const FString& InName) const { return Name.Equals(InName, ESearchCase::CaseSensitive); }
    EFFXChannelKind GetKind() const { return Kind; }
    bool Sends(EFFXChannelKind InKind, const UScriptStruct& InStruct) const { return Kind == InKind && Struct.Get() == &InStruct; }

    bool IsOpen() const { return Section.IsValid(); }

    // Bot: Gives it memory. Without, what it's given goes nowhere.
    virtual void Open(uint32 Session, const FFFXValueShape& Shape);

    // Bot: For one that is open, while FFX is idle at the gate. Send is the number of this send. False when there was no room for all of it, and
    // the rest waits for the next.
    virtual bool Flush(FFFXOwnEndpoint& Endpoint, uint32 Send) = 0;

    const FString Name;

protected:
    // Bot: False when it isn't open, or, with an error in the log, off the game thread, which sends what it is given.
    bool CanTake();

    const EFFXChannelKind Kind;
    const TStrongObjectPtr<const UScriptStruct> Struct;
    TUniquePtr<FFFXChannelSectionWriter> Section;

private:
    bool bMisused = false;
};

class FFFXOutgoingState : public FFFXOutgoingChannel, public IFFXStateSender
{
public:
    FFFXOutgoingState(const FString& InName, const UScriptStruct& InStruct);

    virtual void Set(const void* Value) override;
    virtual void Clear() override;
    virtual bool Flush(FFFXOwnEndpoint& Endpoint, uint32 Send) override;

private:
    bool SendLatest();

    TArray<uint8> Next;
    bool bHasNext = false;
    bool bTouched = false;
    bool bHoldsValue = false;
    TArray<uint8> Sent;
};

class FFFXOutgoingEvents : public FFFXOutgoingChannel, public IFFXEventSender
{
public:
    FFFXOutgoingEvents(const FString& InName, const UScriptStruct& InStruct, TSharedRef<const FFFXRemoteEndpoint> InReceiver);

    virtual bool Send(const void* Value) override;
    virtual bool Flush(FFFXOwnEndpoint& Endpoint, uint32 Send) override;

private:
    void Drop();

    TSharedRef<const FFFXRemoteEndpoint> Receiver;
    TArray<uint8> Pending;
    int32 Count = 0;
    uint32 PendingFor = 0;
};

class FFFXOutgoingStore : public FFFXOutgoingChannel, public IFFXStoreSender
{
public:
    FFFXOutgoingStore(const FString& InName, const UScriptStruct& InStruct);
    virtual ~FFFXOutgoingStore() override;

    virtual void Open(uint32 Session, const FFFXValueShape& Shape) override;
    virtual void Set(const FString& Key, const void* Piece) override;
    virtual void Remove(const FString& Key) override;
    virtual bool Flush(FFFXOwnEndpoint& Endpoint, uint32 Send) override;

private:
    template <typename T>
    using TByKey = TMap<FString, T, FDefaultSetAllocator, FLocKeyMapFuncs<T>>;

    TUniquePtr<FFFXMirrorStoreWriter> Store;
    TByKey<FBlake3Hash> Hashes;
    TByKey<TArray<uint8>> Unsent;
};
