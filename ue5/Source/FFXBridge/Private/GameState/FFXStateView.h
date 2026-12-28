#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"

// Bot: What a channel's latest record means in UE5, worked out when it is first asked for and kept until FFX sends another.
// FFX has sent one before play begins.
template <typename TRecord, typename TValue>
class TFFXStateView
{
public:
    using FConvert = TFunction<TValue(const TRecord&)>;

    TFFXStateView() = default;
    UE_NONCOPYABLE(TFFXStateView);

    // Bot: What names it in the error for asking too early.
    void Open(const TCHAR* InWhat, const TFFXStateReceiver<TRecord>& InReceiver, FConvert InConvert)
    {
        What = InWhat;
        Receiver = InReceiver;
        Convert = MoveTemp(InConvert);
    }

    const TValue& Get() const
    {
        if (ValueRevision != GetRevision())
        {
            ValueRevision = GetRevision();
            if (TRecord Record; Receiver.TryGet(Record)) Value = Convert(Record);
        }
        if (ensureMsgf(Value.IsSet(), TEXT("FFXBridge: asked for FFX's %s before play began. Ask from BeginPlay on, not in a constructor, Initialize or OnWorldBeginPlay."), What))
        {
            return Value.GetValue();
        }
        static const TValue None{};
        return None;
    }

    // Bot: Goes up with each record.
    uint32 GetRevision() const { return Receiver.Channel ? Receiver.Channel->GetChangeCount() : 0; }

private:
    const TCHAR* What = TEXT("");
    TFFXStateReceiver<TRecord> Receiver;
    FConvert Convert;
    mutable TOptional<TValue> Value;
    mutable uint32 ValueRevision = 0;
};
