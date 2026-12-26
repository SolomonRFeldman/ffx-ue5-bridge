#include "Channels/FFXIncomingChannel.h"

#include "Channels/FFXMirrorStoreReader.h"
#include "Channels/Format/FFXValueBytes.h"
#include "Channels/Format/FFXValueDecoder.h"

namespace
{
    const TCHAR* const NotWhole = TEXT("a value is shorter than its fields");

    const TCHAR* DescribeKind(EFFXChannelKind Kind)
    {
        switch (Kind)
        {
        case EFFXChannelKind::State: return TEXT("state");
        case EFFXChannelKind::Event: return TEXT("events");
        default:                     return TEXT("a store");
        }
    }
}

FFFXIncomingChannel::FFFXIncomingChannel(const FString& InName, EFFXChannelKind InKind, const UScriptStruct& InStruct)
    : Name(InName)
    , Kind(InKind)
    , Struct(&InStruct)
{
}

FFFXIncomingChannel::~FFFXIncomingChannel() = default;

bool FFFXIncomingChannel::Receives(const FString& InName, EFFXChannelKind InKind, const UScriptStruct& InStruct) const
{
    return Kind == InKind && Struct.Get() == &InStruct && Name.Equals(InName, ESearchCase::CaseSensitive);
}

void FFFXIncomingChannel::Follow(uint32 InSender)
{
    if (InSender == Sender) return;

    Section = InSender == 0 ? nullptr : MakeUnique<FFFXChannelSectionReader>(InSender, Name);
    LookedAtRevision = 0;
    Decoder.Reset();
    bRefused = false;
    bNew = true;
    Sender = InSender;
    Forget();
}

void FFFXIncomingChannel::Refresh(uint32 Revision, TOptional<uint32> LastSend)
{
    bNew = false;
    if (!Section || bRefused || (!Section->IsFound() && LookedAtRevision == Revision)) return;

    const bool bOpen = Section->Refresh();
    LookedAtRevision = Revision;
    if (!bOpen) return;

    FString Error;
    if (!Decoder && !Match(*Section, Error)) Refuse(Error);
    else if (!Receive(*Section, LastSend)) Refuse(NotWhole);
}

bool FFFXIncomingChannel::Match(const FFFXChannelSectionReader& From, FString& OutError)
{
    if (From.GetKind() != Kind)
    {
        OutError = FString::Printf(TEXT("it holds %s, not %s"), DescribeKind(From.GetKind()), DescribeKind(Kind));
        return false;
    }

    FFFXValueReader Reader(From.GetShape());
    const TSharedPtr<const FFFXValueShape> Shape = FFFXValueShape::Read(Reader);
    if (!Shape)
    {
        OutError = TEXT("its field names and types can't be read");
        return false;
    }
    Decoder = FFFXValueDecoder::Make(*Shape, *Struct, OutError);
    return Decoder.IsValid();
}

void FFFXIncomingChannel::Refuse(const FString& Reason)
{
    bRefused = true;
    Forget();
    Report(Reason);
}

void FFFXIncomingChannel::Report(const FString& Problem) const
{
    UE_LOG(LogTemp, Error, TEXT("[channels] can't read '%s' from FFX: %s"), *Name, *Problem);
}

FFFXIncomingState::FFFXIncomingState(const FString& InName, const UScriptStruct& InStruct)
    : FFFXIncomingChannel(InName, EFFXChannelKind::State, InStruct)
    , Latest(&InStruct)
{
}

bool FFFXIncomingState::TryGet(void* Out) const
{
    if (bHasLatest) Struct->CopyScriptStruct(Out, Latest.GetStructMemory());
    return bHasLatest;
}

bool FFFXIncomingState::Receive(FFFXChannelSectionReader& From, TOptional<uint32> LastSend)
{
    if (!From.TryRead(Sent)) return true;

    From.MarkTaken(Sent);
    if (!Sent.bHasValue)
    {
        Forget();
        return true;
    }

    FFFXValueReader Reader(Sent.Bytes);
    if (!Decoder->Decode(Reader, Latest.GetStructMemory())) return false;
    bHasLatest = true;
    Handlers.Broadcast();
    return true;
}

void FFFXIncomingState::Forget()
{
    if (!bHasLatest) return;

    bHasLatest = false;
    Handlers.Broadcast();
}

FFFXIncomingEvents::FFFXIncomingEvents(const FString& InName, const UScriptStruct& InStruct, uint32 InOwnSession)
    : FFFXIncomingChannel(InName, EFFXChannelKind::Event, InStruct)
    , OwnSession(InOwnSession)
{
}

FFFXIncomingEvents::~FFFXIncomingEvents()
{
    Resize(0);
}

bool FFFXIncomingEvents::Receive(FFFXChannelSectionReader& From, TOptional<uint32> LastSend)
{
    if (!LastSend || !From.TryRead(Sent)) return true;

    // Bot: Those of an earlier send stay in the section until the next ones replace them.
    From.MarkTaken(Sent);
    if (!Sent.bHasValue || LastSend != Sent.Send || Sent.Receiver != OwnSession) return true;

    FFFXValueReader Reader(Sent.Bytes);
    Resize(Reader.Count());
    const int32 Stride = Struct->GetStructureSize();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (!Decoder->Decode(Reader, Events.GetData() + Index * Stride)) return false;
    }
    for (int32 Index = 0; Index < Count; ++Index) Handlers.Broadcast(Events.GetData() + Index * Stride);
    return Reader.IsWhole();
}

void FFFXIncomingEvents::Resize(int32 NewCount)
{
    if (Count > 0) Struct->DestroyStruct(Events.GetData(), Count);
    Count = NewCount;
    Events.SetNumUninitialized(Count * Struct->GetStructureSize(), EAllowShrinking::No);
    if (Count > 0) Struct->InitializeStruct(Events.GetData(), Count);
}

FFFXIncomingStore::FFFXIncomingStore(const FString& InName, const UScriptStruct& InStruct)
    : FFFXIncomingChannel(InName, EFFXChannelKind::Store, InStruct)
{
}

FFFXIncomingStore::~FFFXIncomingStore() = default;

TArray<FString> FFFXIncomingStore::GetKeys() const
{
    return Store ? Store->GetKeys() : TArray<FString>();
}

bool FFFXIncomingStore::TryGet(const FString& Key, void* Out) const
{
    TArray<uint8> Bytes;
    if (!Store || !Decoder || !Store->Copy(Key, Bytes)) return false;

    FFFXValueReader Reader(Bytes);
    if (Decoder->Decode(Reader, Out)) return true;

    Report(FString::Printf(TEXT("piece %s: %s"), *Key, NotWhole));
    return false;
}

bool FFFXIncomingStore::Receive(FFFXChannelSectionReader& From, TOptional<uint32> LastSend)
{
    if (!Store) Store = MakeUnique<FFFXMirrorStoreReader>(FFXChannelLayout::StoreName(Sender, Name));
    Store->Refresh();
    Raise(Store->TakeChanged());
    return true;
}

void FFFXIncomingStore::Forget()
{
    if (!Store) return;

    const TArray<FString> Keys = Store->GetKeys();
    Store.Reset();
    Raise(Keys);
}

void FFFXIncomingStore::Raise(const TArray<FString>& Keys)
{
    for (const FString& Key : Keys) Handlers.Broadcast(Key);
}
