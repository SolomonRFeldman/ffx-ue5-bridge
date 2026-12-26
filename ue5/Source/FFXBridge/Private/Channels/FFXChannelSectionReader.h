#pragma once

#include "Channels/FFXChannelLayout.h"
#include "FFXGenerationalSection.h"

// Bot: A value as it was sent, with no bytes when its sender cleared it.
struct FFFXSentValue
{
    TArray<uint8> Bytes;
    bool bHasValue = false;
    uint32 Send = 0;
    uint32 Receiver = 0;
    uint32 Sequence = 0;
};

// Bot: One channel's shared memory as its receiver reads it.
class FFFXChannelSectionReader
{
public:
    FFFXChannelSectionReader(uint32 Session, const FString& Name);

    bool IsFound() const { return bFound; }
    EFFXChannelKind GetKind() const { return Kind; }
    const TArray<uint8>& GetShape() const { return Shape; }

    // Bot: False while its sender hasn't opened it.
    bool Refresh();

    // Bot: False when nothing was sent since the value last taken.
    bool TryRead(FFFXSentValue& Sent) const;
    void MarkTaken(const FFFXSentValue& Sent) { Taken = Sent.Sequence; }

private:
    FFXGenerationalSection Section;
    bool bFound = false;
    EFFXChannelKind Kind = EFFXChannelKind::State;
    TArray<uint8> Shape;
    uint32 Taken = 0;
};
