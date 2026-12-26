#include "Channels/FFXMirrorStoreWriter.h"

#include "Channels/FFXMirrorStoreLayout.h"

FFFXMirrorStoreWriter::FFFXMirrorStoreWriter(const FString& InName, uint32 InSession)
    : Name(InName)
    , Session(InSession)
    , Directory(InName, FFXMirrorStoreLayout::Version, InSession)
    , LastPayloadId(GetTypeHash(FGuid::NewGuid()) >> 2)
{
}

bool FFFXMirrorStoreWriter::Publish(const FString& Key, TConstArrayView<uint8> Bytes)
{
    TUniquePtr<FPayload> Payload = MakeUnique<FPayload>();
    Payload->Id = ++LastPayloadId;
    Payload->Length = Bytes.Num();
    if (!Payload->Section.Open(*FFXMirrorStoreLayout::PayloadName(Name, Session, Payload->Id), Bytes.Num(), true)) return false;
    Payload->Section.WriteBytes(0, Bytes.GetData(), Bytes.Num());

    Unlist(Key);
    Payloads.Add(Key, MoveTemp(Payload));
    bChanged = true;
    return true;
}

void FFFXMirrorStoreWriter::Withdraw(const FString& Key)
{
    if (Unlist(Key)) bChanged = true;
}

bool FFFXMirrorStoreWriter::Commit()
{
    if (!bChanged) return true;

    int32 Size = FFXMirrorStoreLayout::OffEntries;
    for (const auto& Each : Payloads) Size += FFXMirrorStoreLayout::EntryKey + FTCHARToUTF8(*Each.Key).Length();

    FFXSharedMemoryChannel* const Listing = Directory.Replace(Size);
    if (!Listing) return false;

    Listing->WriteUInt32(FFXMirrorStoreLayout::OffEntryCount, Payloads.Num());
    int32 At = FFXMirrorStoreLayout::OffEntries;
    for (const auto& Each : Payloads)
    {
        const FTCHARToUTF8 Key(*Each.Key);
        Listing->WriteUInt32(At + FFXMirrorStoreLayout::EntryPayloadId, Each.Value->Id);
        Listing->WriteUInt32(At + FFXMirrorStoreLayout::EntryLength, Each.Value->Length);
        Listing->WriteUInt32(At + FFXMirrorStoreLayout::EntryKeyLength, Key.Length());
        Listing->WriteBytes(At + FFXMirrorStoreLayout::EntryKey, reinterpret_cast<const uint8*>(Key.Get()), Key.Length());
        At += FFXMirrorStoreLayout::EntryKey + Key.Length();
    }

    Directory.Publish();
    bChanged = false;
    Unlisted.Reset();
    return true;
}

bool FFFXMirrorStoreWriter::Unlist(const FString& Key)
{
    TUniquePtr<FPayload> Payload;
    if (!Payloads.RemoveAndCopyValue(Key, Payload)) return false;

    Unlisted.Add(MoveTemp(Payload));
    return true;
}
