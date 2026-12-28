#include "Channels/FFXIncomingChannel.h"

#include "Channels/FFXChannelLog.h"
#include "Channels/FFXMirrorStoreReader.h"
#include "Channels/Format/FFXValueBytes.h"
#include "Channels/Format/FFXValueDecoder.h"

namespace
{
    // Bot: About ten seconds of FFX's, by when a mod in both games has opened its channels in both.
    constexpr int32 UpdatesUntilMissed = 300;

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
    UpdatesMissed = 0;
    Decoder.Reset();
    bRefused = false;
    Sender = InSender;
    Forget();
}

void FFFXIncomingChannel::Refresh(uint32 Revision, TOptional<uint32> LastSend)
{
    if (!Section || bRefused) return;
    if (!Section->IsFound() && LookedAtRevision == Revision)
    {
        if (LastSend && ++UpdatesMissed == UpdatesUntilMissed) ReportMissing();
        return;
    }

    const bool bOpen = Section->Refresh();
    LookedAtRevision = Revision;
    if (!bOpen) return;

    FString Error;
    if ((!Decoder && !Match(*Section, Error)) || !Receive(*Section, LastSend, Error)) Refuse(Error);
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
    FFXChannelLog::Get().Error(FString::Printf(TEXT("can't read '%s' from FFX: %s"), *Name, *Problem));
}

void FFFXIncomingChannel::ReportMissing()
{
    FFXChannelLog::Get().Warning(FString::Printf(TEXT("nothing in FFX sends '%s'; is the mod's Fahrenheit half installed, and does it use this name?"), *Name));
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

FDelegateHandle FFFXIncomingState::Subscribe(const UObject* Owner, TFunction<void()> Handler)
{
    if (bHasLatest) Handler();
    return Handlers.AddWeakLambda(Owner, MoveTemp(Handler));
}

void FFFXIncomingState::Raise()
{
    if (!bChanged) return;

    bChanged = false;
    Handlers.Broadcast();
}

bool FFFXIncomingState::Receive(FFFXChannelSectionReader& From, TOptional<uint32> LastSend, FString& OutError)
{
    if (!From.TryRead(Sent)) return true;

    From.MarkTaken(Sent);
    if (!Sent.bHasValue)
    {
        Forget();
        return true;
    }

    FFFXValueReader Reader(Sent.Bytes);
    if (!Decoder->Decode(Reader, Latest.GetStructMemory()))
    {
        OutError = Reader.GetProblem();
        return false;
    }
    bHasLatest = bChanged = true;
    ++ChangeCount;
    return true;
}

void FFFXIncomingState::Forget()
{
    if (!bHasLatest) return;

    bHasLatest = false;
    bChanged = true;
    ++ChangeCount;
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

void FFFXIncomingEvents::Raise()
{
    if (bRaised) return;

    bRaised = true;
    for (int32 Index = 0; Index < Count; ++Index) Handlers.Broadcast(Events.GetData() + Index * Struct->GetStructureSize());
}

bool FFFXIncomingEvents::Receive(FFFXChannelSectionReader& From, TOptional<uint32> LastSend, FString& OutError)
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
        if (!Decoder->Decode(Reader, Events.GetData() + Index * Stride)) break;
    }
    bRaised = false;
    if (!Reader.IsWhole()) OutError = Reader.GetProblem();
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

    bool bReported = false;
    Unreadable.Add(Key, &bReported);
    if (!bReported) Report(FString::Printf(TEXT("piece %s: %s"), *Key, *Reader.GetProblem()));
    return false;
}

bool FFFXIncomingStore::Receive(FFFXChannelSectionReader& From, TOptional<uint32> LastSend, FString& OutError)
{
    if (!Store) Store = MakeUnique<FFFXMirrorStoreReader>(FFXChannelLayout::StoreName(Sender, Name));
    Store->Refresh();
    ChangedKeys.Append(Store->TakeChanged());
    return true;
}

void FFFXIncomingStore::Forget()
{
    if (!Store) return;

    ChangedKeys.Append(Store->GetKeys());
    Store.Reset();
    Unreadable.Reset();
}

FDelegateHandle FFFXIncomingStore::Subscribe(const UObject* Owner, TFunction<void(const FString&)> Handler)
{
    for (const FString& Key : GetKeys()) Handler(Key);
    return Handlers.AddWeakLambda(Owner, MoveTemp(Handler));
}

void FFFXIncomingStore::Raise()
{
    const TArray<FString> Keys = ChangedKeys.Array();
    ChangedKeys.Reset();
    for (const FString& Key : Keys) Handlers.Broadcast(Key);
}
