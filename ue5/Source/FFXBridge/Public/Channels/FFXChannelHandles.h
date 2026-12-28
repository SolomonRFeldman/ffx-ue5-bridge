#pragma once

#include "CoreMinimal.h"

// Bot: A channel without its struct's type. Use the T... ones below, which UFFXChannelSubsystem hands out.
class IFFXStateSender
{
public:
    virtual ~IFFXStateSender() = default;
    virtual void Set(const void* Value) = 0;
    virtual void Clear() = 0;
};

class IFFXStateReceiver
{
public:
    virtual ~IFFXStateReceiver() = default;
    virtual bool TryGet(void* Out) const = 0;
    virtual uint32 GetChangeCount() const = 0;
    virtual FDelegateHandle Subscribe(const UObject* Owner, TFunction<void()> Handler) = 0;
    virtual void Unsubscribe(FDelegateHandle Handle) = 0;
};

class IFFXEventSender
{
public:
    virtual ~IFFXEventSender() = default;
    virtual bool Send(const void* Value) = 0;
};

class IFFXEventReceiver
{
public:
    virtual ~IFFXEventReceiver() = default;
    virtual FDelegateHandle Subscribe(const UObject* Owner, TFunction<void(const void*)> Handler) = 0;
    virtual void Unsubscribe(FDelegateHandle Handle) = 0;
};

class IFFXStoreSender
{
public:
    virtual ~IFFXStoreSender() = default;
    virtual void Set(const FString& Key, const void* Piece) = 0;
    virtual void Remove(const FString& Key) = 0;
};

class IFFXStoreReceiver
{
public:
    virtual ~IFFXStoreReceiver() = default;
    virtual TArray<FString> GetKeys() const = 0;
    virtual bool TryGet(const FString& Key, void* Out) const = 0;
    virtual FDelegateHandle Subscribe(const UObject* Owner, TFunction<void(const FString&)> Handler) = 0;
    virtual void Unsubscribe(FDelegateHandle Handle) = 0;
};

// Bot: The channels, by the names the mod's have. Each is a handle: copy it freely, and keep it for as long as it's used.
// A handler is called as an update comes in, once every channel is read and before anything ticks, for as long as Owner
// lives or until it unsubscribes. Game thread only.

// Bot: The latest value of something.
template <typename T>
class TFFXStateSender
{
public:
    TFFXStateSender() = default;
    explicit TFFXStateSender(TSharedRef<IFFXStateSender> InChannel) : Channel(InChannel) {}

    // Bot: The value FFX has from its next step on. It crosses only when it differs.
    void Set(const T& Value) const { Channel->Set(&Value); }

    // Bot: There is no value any more: FFX's TryGet returns false until the next Set.
    void Clear() const { Channel->Clear(); }

private:
    TSharedPtr<IFFXStateSender> Channel;
};

template <typename TRecord, typename TValue>
class TFFXStateView;

// Bot: The latest value FFX set.
template <typename T>
class TFFXStateReceiver
{
public:
    TFFXStateReceiver() = default;
    explicit TFFXStateReceiver(TSharedRef<IFFXStateReceiver> InChannel) : Channel(InChannel) {}

    // Bot: False, leaving Value alone, while FFX has set none or isn't running.
    bool TryGet(T& Value) const { return Channel->TryGet(&Value); }

    // Bot: FFX set another value, cleared it or stopped. Handler is called at once when there is a value already.
    FDelegateHandle Changed(const UObject* Owner, TFunction<void()> Handler) const { return Channel->Subscribe(Owner, MoveTemp(Handler)); }
    void Unsubscribe(FDelegateHandle Handle) const { Channel->Unsubscribe(Handle); }

private:
    template <typename TRecord, typename TValue>
    friend class TFFXStateView;

    TSharedPtr<IFFXStateReceiver> Channel;
};

// Bot: What happens, one by one. FFX receives each once.
template <typename T>
class TFFXEventSender
{
public:
    TFFXEventSender() = default;
    explicit TFFXEventSender(TSharedRef<IFFXEventSender> InChannel) : Channel(InChannel) {}

    // Bot: Sends one with FFX's next step. False while FFX isn't running or is still starting, as it would miss it.
    bool Send(const T& Value) const { return Channel->Send(&Value); }

private:
    TSharedPtr<IFFXEventSender> Channel;
};

// Bot: What happens in FFX, in order.
template <typename T>
class TFFXEventReceiver
{
public:
    TFFXEventReceiver() = default;
    explicit TFFXEventReceiver(TSharedRef<IFFXEventReceiver> InChannel) : Channel(InChannel) {}

    // Bot: Calls Handler for each one FFX sends. One sent before the channel opened isn't heard of.
    FDelegateHandle Received(const UObject* Owner, TFunction<void(const T&)> Handler) const
    {
        return Channel->Subscribe(Owner, [Handler = MoveTemp(Handler)](const void* Event) { Handler(*static_cast<const T*>(Event)); });
    }
    void Unsubscribe(FDelegateHandle Handle) const { Channel->Unsubscribe(Handle); }

private:
    TSharedPtr<IFFXEventReceiver> Channel;
};

// Bot: Large pieces by key that rarely change.
template <typename T>
class TFFXStoreSender
{
public:
    TFFXStoreSender() = default;
    explicit TFFXStoreSender(TSharedRef<IFFXStoreSender> InChannel) : Channel(InChannel) {}

    // Bot: Keeps a piece under a key, in place of the one there. An equal one changes nothing.
    void Set(const FString& Key, const T& Piece) const { Channel->Set(Key, &Piece); }
    void Remove(const FString& Key) const { Channel->Remove(Key); }

private:
    TSharedPtr<IFFXStoreSender> Channel;
};

// Bot: Large pieces FFX keeps by key. Each is read from shared memory when asked for.
template <typename T>
class TFFXStoreReceiver
{
public:
    TFFXStoreReceiver() = default;
    explicit TFFXStoreReceiver(TSharedRef<IFFXStoreReceiver> InChannel) : Channel(InChannel) {}

    TArray<FString> GetKeys() const { return Channel->GetKeys(); }

    // Bot: False, leaving Piece alone, when FFX keeps nothing under the key.
    bool TryGet(const FString& Key, T& Piece) const { return Channel->TryGet(Key, &Piece); }

    // Bot: The piece under this key came, was replaced or left, as every one does once FFX stops. Handler is called at once
    // for each key there already.
    FDelegateHandle Changed(const UObject* Owner, TFunction<void(const FString& Key)> Handler) const { return Channel->Subscribe(Owner, MoveTemp(Handler)); }
    void Unsubscribe(FDelegateHandle Handle) const { Channel->Unsubscribe(Handle); }

private:
    TSharedPtr<IFFXStoreReceiver> Channel;
};
