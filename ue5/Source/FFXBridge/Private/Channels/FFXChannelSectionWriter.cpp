#include "Channels/FFXChannelSectionWriter.h"

#include "Channels/FFXChannelEndpoints.h"
#include "Channels/Format/FFXValueBytes.h"
#include "Channels/Format/FFXValueShape.h"

FFFXChannelSectionWriter::FFFXChannelSectionWriter(uint32 Session, const FString& Name, EFFXChannelKind InKind, const FFFXValueShape& InShape)
    : Section(FFXChannelLayout::SectionName(Session, Name), FFXChannelLayout::Version, Session)
    , Kind(InKind)
{
    FFFXValueWriter Writer;
    InShape.Write(Writer);
    Shape = MoveTemp(Writer.Bytes);
}

bool FFFXChannelSectionWriter::EnsurePublished(FFFXOwnEndpoint& Endpoint)
{
    if (Capacity >= 0) return true;
    if (!Clear()) return false;

    Endpoint.AnnounceChannel();
    return true;
}

bool FFFXChannelSectionWriter::Clear()
{
    return Write({}, FFXChannelLayout::NoValue, 0, 0);
}

bool FFFXChannelSectionWriter::Write(TConstArrayView<uint8> Value, uint32 Send, uint32 Receiver)
{
    return Write(Value, Value.Num(), Send, Receiver);
}

bool FFFXChannelSectionWriter::Write(TConstArrayView<uint8> Value, uint32 Length, uint32 Send, uint32 Receiver)
{
    const bool bGrows = Value.Num() > Capacity;
    const int32 Room = bGrows ? Value.Num() * 2 : Capacity;
    FFXSharedMemoryChannel* const Target = bGrows ? Section.Replace(FFXChannelLayout::OffShape + Shape.Num() + Room) : &Section.Current();
    if (!Target) return false;

    Capacity = Room;
    FFXSharedMemoryChannel& Out = *Target;

    Out.WriteUInt32(FFXChannelLayout::OffSequence, ++Sequence);
    FPlatformMisc::MemoryBarrier();
    if (bGrows)
    {
        Out.WriteUInt32(FFXChannelLayout::OffKind, static_cast<uint32>(Kind));
        Out.WriteUInt32(FFXChannelLayout::OffShapeLength, Shape.Num());
        Out.WriteBytes(FFXChannelLayout::OffShape, Shape.GetData(), Shape.Num());
    }
    Out.WriteUInt32(FFXChannelLayout::OffLength, Length);
    Out.WriteUInt32(FFXChannelLayout::OffSend, Send);
    Out.WriteUInt32(FFXChannelLayout::OffReceiver, Receiver);
    Out.WriteBytes(FFXChannelLayout::OffShape + Shape.Num(), Value.GetData(), Value.Num());
    FPlatformMisc::MemoryBarrier();
    Out.WriteUInt32(FFXChannelLayout::OffSequence, ++Sequence);
    if (bGrows) Section.Publish();
    return true;
}
