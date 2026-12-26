#include "Channels/FFXMirrorStoreReader.h"

#include "Channels/FFXMirrorStoreLayout.h"

using namespace FFXMirrorStoreLayout;

FFFXMirrorStoreReader::FFFXMirrorStoreReader(const FString& InName)
    : Name(InName)
    , Directory(InName, Version)
{
}

TArray<FString> FFFXMirrorStoreReader::GetKeys() const
{
    TArray<FString> Keys;
    Payloads.GetKeys(Keys);
    return Keys;
}

void FFFXMirrorStoreReader::Refresh()
{
    if (!bFound && !Directory.Open()) return;
    bFound = true;

    if (Directory.Refresh() != FFXGenerationalSection::EChange::None) Relist(Directory.Current());
}

bool FFFXMirrorStoreReader::Copy(const FString& Key, TArray<uint8>& Out)
{
    if (!Payloads.Contains(Key)) return false;
    if (CopyListed(Key, Out)) return true;

    // Bot: A payload is freed as it is replaced, so one that is gone has a successor in a newer directory.
    Refresh();
    return CopyListed(Key, Out);
}

void FFFXMirrorStoreReader::Relist(const FFXSharedMemoryChannel& Listing)
{
    FPayloads Listed;
    int32 At = OffEntries;
    for (int32 Left = Listing.ReadUInt32(OffEntryCount); Left > 0; --Left)
    {
        const int32 KeyLength = Listing.ReadUInt32(At + EntryKeyLength);
        const FUtf8StringView Key(reinterpret_cast<const UTF8CHAR*>(Listing.BytesAt(At + EntryKey)), KeyLength);
        Listed.Add(FString(Key), { Listing.ReadUInt32(At + EntryPayloadId), static_cast<int32>(Listing.ReadUInt32(At + EntryLength)) });
        At += EntryKey + KeyLength;
    }

    // Bot: AddUnique would take keys that differ in case for one.
    const auto MarkChanged = [this](const FString& Key)
    {
        if (!Changed.ContainsByPredicate([&Key](const FString& Known) { return Known.Equals(Key, ESearchCase::CaseSensitive); })) Changed.Add(Key);
    };
    for (const TPair<FString, FPayload>& Known : Payloads)
    {
        const FPayload* Now = Listed.Find(Known.Key);
        if (!Now || Now->Id != Known.Value.Id) MarkChanged(Known.Key);
    }
    for (const TPair<FString, FPayload>& Now : Listed)
    {
        if (!Payloads.Contains(Now.Key)) MarkChanged(Now.Key);
    }
    Payloads = MoveTemp(Listed);
}

bool FFFXMirrorStoreReader::CopyListed(const FString& Key, TArray<uint8>& Out) const
{
    const FPayload* Payload = Payloads.Find(Key);
    if (!Payload) return false;

    FFXSharedMemoryChannel Section;
    if (!Section.OpenExisting(*PayloadName(Name, Directory.GetSession(), Payload->Id), Payload->Length)) return false;

    Out.SetNumUninitialized(Payload->Length);
    Section.ReadBytes(0, Out.GetData(), Payload->Length);
    return true;
}
