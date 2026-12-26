#pragma once

#include "Channels/FFXChannelLayout.h"
#include "Channels/FFXGenerationalSectionWriter.h"

class FFFXOwnEndpoint;
struct FFFXValueShape;

// Bot: One channel's shared memory as its sender writes it. A value is written in place while it fits; one that doesn't
// gets a new section with room for twice its size. Each call is false when there is no room, and nothing has changed then.
class FFFXChannelSectionWriter
{
public:
    FFFXChannelSectionWriter(uint32 Session, const FString& Name, EFFXChannelKind InKind, const FFFXValueShape& InShape);

    // Bot: Before each send. Makes the channel's memory and tells the receiver of it, the first time there is room.
    bool EnsurePublished(FFFXOwnEndpoint& Endpoint);

    bool Clear();
    bool Write(TConstArrayView<uint8> Value, uint32 Send = 0, uint32 Receiver = 0);

private:
    bool Write(TConstArrayView<uint8> Value, uint32 Length, uint32 Send, uint32 Receiver);

    FFFXGenerationalSectionWriter Section;
    EFFXChannelKind Kind;
    TArray<uint8> Shape;
    int32 Capacity = -1;
    uint32 Sequence = 0;
};
