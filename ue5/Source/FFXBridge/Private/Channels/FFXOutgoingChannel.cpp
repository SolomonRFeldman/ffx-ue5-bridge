#include "Channels/FFXOutgoingChannel.h"

#include "Channels/FFXChannelEndpoints.h"
#include "Channels/FFXChannelLog.h"
#include "Channels/FFXMirrorStoreWriter.h"
#include "Channels/Format/FFXValueBytes.h"
#include "Channels/Format/FFXValueEncoder.h"

void FFFXOutgoingChannel::Open(uint32 Session, const FFFXValueShape& Shape)
{
    Section = MakeUnique<FFFXChannelSectionWriter>(Session, Name, Kind, Shape);
}

bool FFFXOutgoingChannel::CanTake()
{
    if (!Section) return false;
    if (IsInGameThread()) return true;

    if (!bMisused) FFXChannelLog::Get().Error(FString::Printf(TEXT("'%s' was used off the game thread, and ignored it"), *Name));
    bMisused = true;
    return false;
}

FFFXOutgoingState::FFFXOutgoingState(const FString& InName, const UScriptStruct& InStruct)
    : FFFXOutgoingChannel(InName, EFFXChannelKind::State, InStruct)
{
}

void FFFXOutgoingState::Set(const void* Value)
{
    if (!CanTake()) return;

    FFFXValueWriter Writer;
    FFXValueEncoder::Encode(*Struct, Value, Writer);
    Next = MoveTemp(Writer.Bytes);
    bHasNext = true;
    bTouched = true;
}

void FFFXOutgoingState::Clear()
{
    if (!CanTake()) return;

    bHasNext = false;
    bTouched = true;
}

bool FFFXOutgoingState::Flush(FFFXOwnEndpoint& Endpoint, uint32 Send)
{
    if (!Section->EnsurePublished(Endpoint)) return false;
    if (!bTouched) return true;

    bTouched = !SendLatest();
    return !bTouched;
}

bool FFFXOutgoingState::SendLatest()
{
    if (!bHasNext)
    {
        if (bHoldsValue && !Section->Clear()) return false;
        bHoldsValue = false;
        return true;
    }

    if (bHoldsValue && Next == Sent) return true;
    if (!Section->Write(Next)) return false;

    bHoldsValue = true;
    Swap(Next, Sent);
    return true;
}

FFFXOutgoingEvents::FFFXOutgoingEvents(const FString& InName, const UScriptStruct& InStruct, TSharedRef<const FFFXRemoteEndpoint> InReceiver)
    : FFFXOutgoingChannel(InName, EFFXChannelKind::Event, InStruct)
    , Receiver(InReceiver)
{
}

bool FFFXOutgoingEvents::Send(const void* Value)
{
    if (!CanTake() || !Receiver->IsInStep()) return false;

    if (PendingFor != Receiver->GetSession()) Drop();
    PendingFor = Receiver->GetSession();
    FFFXValueWriter Writer;
    FFXValueEncoder::Encode(*Struct, Value, Writer);
    Pending.Append(Writer.Bytes);
    ++Count;
    return true;
}

bool FFFXOutgoingEvents::Flush(FFFXOwnEndpoint& Endpoint, uint32 Send)
{
    if (!Section->EnsurePublished(Endpoint)) return false;
    if (PendingFor != Receiver->GetSession()) Drop();
    if (Count == 0) return true;

    FFFXValueWriter Batch;
    Batch.Number(Count);
    Batch.Bytes.Append(Pending);
    if (!Section->Write(Batch.Bytes, Send, PendingFor)) return false;

    Drop();
    return true;
}

void FFFXOutgoingEvents::Drop()
{
    Pending.Reset();
    Count = 0;
}

FFFXOutgoingStore::FFFXOutgoingStore(const FString& InName, const UScriptStruct& InStruct)
    : FFFXOutgoingChannel(InName, EFFXChannelKind::Store, InStruct)
{
}

FFFXOutgoingStore::~FFFXOutgoingStore() = default;

void FFFXOutgoingStore::Open(uint32 Session, const FFFXValueShape& Shape)
{
    FFFXOutgoingChannel::Open(Session, Shape);
    Store = MakeUnique<FFFXMirrorStoreWriter>(FFXChannelLayout::StoreName(Session, Name), Session);
}

void FFFXOutgoingStore::Set(const FString& Key, const void* Piece)
{
    if (!CanTake()) return;

    FFFXValueWriter Writer;
    FFXValueEncoder::Encode(*Struct, Piece, Writer);
    const FBlake3Hash Hash = FBlake3::HashBuffer(Writer.Bytes.GetData(), Writer.Bytes.Num());
    if (const FBlake3Hash* Known = Hashes.Find(Key); Known && *Known == Hash) return;

    Unsent.Add(Key, MoveTemp(Writer.Bytes));
    Hashes.Add(Key, Hash);
}

void FFFXOutgoingStore::Remove(const FString& Key)
{
    if (!CanTake() || Hashes.Remove(Key) == 0) return;

    Unsent.Remove(Key);
    Store->Withdraw(Key);
}

bool FFFXOutgoingStore::Flush(FFFXOwnEndpoint& Endpoint, uint32 Send)
{
    if (!Section->EnsurePublished(Endpoint)) return false;

    // Bot: One that can't be published waits for the next send and holds up no other.
    for (auto Piece = Unsent.CreateIterator(); Piece; ++Piece)
    {
        if (Store->Publish(Piece.Key(), Piece.Value())) Piece.RemoveCurrent();
    }
    return Store->Commit() && Unsent.IsEmpty();
}
