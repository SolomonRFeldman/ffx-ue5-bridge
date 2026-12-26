#pragma once

#include "Channels/FFXChannelLayout.h"
#include "Channels/FFXGenerationalSectionWriter.h"

class FFFXOwnEndpoint;
class UScriptStruct;
struct FFFXValueShape;

// Bot: One channel UE5 sends. What is set or sent waits here until Flush, while FFX is idle at the gate.
class FFFXOutgoingChannel
{
public:
    // Bot: Null, with an error in the log, when the struct can't be sent.
    static TUniquePtr<FFFXOutgoingChannel> Open(FFFXOwnEndpoint& Endpoint, const FString& Name, EFFXChannelKind Kind, const UScriptStruct& Struct);

    // Bot: False, with an error in the log, when the channel was opened as another kind or with another struct.
    bool Accepts(EFFXChannelKind InKind, const UScriptStruct& InStruct);

    void Set(const void* Value);
    void Clear();
    void Add(const void* Message);
    void DropMessages();

    // Bot: Messages are for the FFX of that session alone, so a restarted one never takes the last one's.
    void Flush(uint32 FfxSession);

    FString Describe() const;

private:
    FFFXOutgoingChannel(FFFXOwnEndpoint& Endpoint, const FString& InName, EFFXChannelKind InKind, const UScriptStruct& InStruct, TSharedRef<const FFFXValueShape> InShape);

    // Bot: False when there is no room for it; nothing has changed then.
    bool Write(TConstArrayView<uint8> Value, uint32 Length, uint32 Stamp);

    FString Name;
    EFFXChannelKind Kind;
    TWeakObjectPtr<const UScriptStruct> Struct;
    TSharedRef<const FFFXValueShape> Shape;
    TArray<uint8> ShapeBytes;
    FFFXGenerationalSectionWriter Section;
    uint32 Sequence = 0;
    int32 Capacity = -1;

    // Bot: A state's value, unset while cleared.
    TOptional<TArray<uint8>> Latest;
    TOptional<TArray<uint8>> Written;

    // Bot: Messages not yet flushed.
    TArray<uint8> Pending;
    int32 PendingCount = 0;

    bool bWarned = false;
};
