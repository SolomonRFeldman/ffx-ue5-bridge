#include "Channels/FFXOutgoingChannel.h"

#include "Channels/FFXChannelEndpoints.h"
#include "Channels/Format/FFXValueBytes.h"
#include "Channels/Format/FFXValueEncoder.h"
#include "Channels/Format/FFXValueShape.h"
#include "Channels/Format/FFXValueText.h"

TUniquePtr<FFFXOutgoingChannel> FFFXOutgoingChannel::Open(FFFXOwnEndpoint& Endpoint, const FString& Name, EFFXChannelKind Kind, const UScriptStruct& Struct)
{
    FString Error;
    const TSharedPtr<const FFFXValueShape> Shape = FFFXValueShape::Of(Struct, Error);
    if (!Shape)
    {
        UE_LOG(LogTemp, Error, TEXT("[channels] '%s' can't send %s: %s"), *Name, *Struct.GetStructCPPName(), *Error);
        return nullptr;
    }
    TUniquePtr<FFFXOutgoingChannel> Channel(new FFFXOutgoingChannel(Endpoint, Name, Kind, Struct, Shape.ToSharedRef()));
    Channel->Write({}, FFXChannelLayout::NoValue, 0);
    Endpoint.AnnounceChannel();
    return Channel;
}

FFFXOutgoingChannel::FFFXOutgoingChannel(FFFXOwnEndpoint& Endpoint, const FString& InName, EFFXChannelKind InKind, const UScriptStruct& InStruct, TSharedRef<const FFFXValueShape> InShape)
    : Name(InName)
    , Kind(InKind)
    , Struct(&InStruct)
    , Shape(InShape)
    , Section(FFXChannelLayout::SectionName(Endpoint.GetSession(), InName), FFXChannelLayout::Version, Endpoint.GetSession())
{
    FFFXValueWriter Writer;
    Shape->Write(Writer);
    ShapeBytes = MoveTemp(Writer.Bytes);
}

bool FFFXOutgoingChannel::Accepts(EFFXChannelKind InKind, const UScriptStruct& InStruct)
{
    if (Kind == InKind && Struct == &InStruct) return true;
    if (!bWarned)
    {
        bWarned = true;
        UE_LOG(LogTemp, Error, TEXT("[channels] '%s' already sends %s as %s, so it can't send %s as %s; give one of them another name"), *Name,
            Struct.IsValid() ? *Struct->GetStructCPPName() : TEXT("a struct that's gone"), Kind == EFFXChannelKind::State ? TEXT("state") : TEXT("messages"),
            *InStruct.GetStructCPPName(), InKind == EFFXChannelKind::State ? TEXT("state") : TEXT("messages"));
    }
    return false;
}

void FFFXOutgoingChannel::Set(const void* Value)
{
    FFFXValueWriter Writer;
    FFXValueEncoder::Encode(*Struct, Value, Writer);
    Latest = MoveTemp(Writer.Bytes);
}

void FFFXOutgoingChannel::Clear()
{
    Latest.Reset();
}

void FFFXOutgoingChannel::Add(const void* Message)
{
    FFFXValueWriter Writer;
    FFXValueEncoder::Encode(*Struct, Message, Writer);
    Pending.Append(Writer.Bytes);
    ++PendingCount;
}

void FFFXOutgoingChannel::DropMessages()
{
    Pending.Reset();
    PendingCount = 0;
}

void FFFXOutgoingChannel::Flush(uint32 FfxSession)
{
    if (Kind == EFFXChannelKind::State)
    {
        if (Latest == Written) return;
        if (Latest ? Write(*Latest, Latest->Num(), 0) : Write({}, FFXChannelLayout::NoValue, 0)) Written = Latest;
        return;
    }
    if (PendingCount == 0) return;

    FFFXValueWriter Batch;
    Batch.Number(PendingCount);
    Batch.Bytes.Append(Pending);
    if (Write(Batch.Bytes, Batch.Bytes.Num(), FfxSession)) DropMessages();
}

bool FFFXOutgoingChannel::Write(TConstArrayView<uint8> Value, uint32 Length, uint32 Stamp)
{
    const bool bGrows = Value.Num() > Capacity;
    const int32 Room = bGrows ? Value.Num() * 2 : Capacity;
    FFXSharedMemoryChannel* const Target = bGrows ? Section.Replace(FFXChannelLayout::OffShape + ShapeBytes.Num() + Room) : &Section.Current();
    if (!Target) return false;

    Capacity = Room;
    FFXSharedMemoryChannel& Out = *Target;

    // Bot: Odd while writing, so the mod never takes a value caught half written.
    Out.WriteUInt32(FFXChannelLayout::OffSequence, ++Sequence);
    FPlatformMisc::MemoryBarrier();
    if (bGrows)
    {
        Out.WriteUInt32(FFXChannelLayout::OffKind, static_cast<uint32>(Kind));
        Out.WriteUInt32(FFXChannelLayout::OffShapeLength, ShapeBytes.Num());
        Out.WriteBytes(FFXChannelLayout::OffShape, ShapeBytes.GetData(), ShapeBytes.Num());
    }
    Out.WriteUInt32(FFXChannelLayout::OffLength, Length);
    Out.WriteUInt32(FFXChannelLayout::OffStamp, Stamp);
    Out.WriteBytes(FFXChannelLayout::OffShape + ShapeBytes.Num(), Value.GetData(), Value.Num());
    FPlatformMisc::MemoryBarrier();
    Out.WriteUInt32(FFXChannelLayout::OffSequence, ++Sequence);
    if (bGrows) Section.Publish();
    return true;
}

FString FFFXOutgoingChannel::Describe() const
{
    if (Kind == EFFXChannelKind::Messages) return FString::Printf(TEXT("messages to FFX, %d waiting"), PendingCount);
    if (!Latest) return TEXT("state to FFX, not set");

    FFFXValueReader Reader(*Latest);
    return TEXT("state to FFX") + FFXValueText::Describe(*Shape, Reader, 1);
}
