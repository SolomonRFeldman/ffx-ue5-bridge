#include "Channels/FFXMirrorStore.h"

namespace
{
    constexpr uint32 MirrorStoreLayoutVersion = 3;

    constexpr int32 OffEntryCount = 0;
    constexpr int32 OffEntries    = 16;

    constexpr int32 EntryPayloadId = 0;
    constexpr int32 EntryLength    = 4;
    constexpr int32 EntryKeyLength = 8;
    constexpr int32 EntryKey       = 12;
}

FFXMirrorStore::FFXMirrorStore(const FString& InName)
    : Name(InName)
    , Directory(InName, MirrorStoreLayoutVersion)
{
}

bool FFXMirrorStore::Open()
{
    if (!Directory.Open()) return false;

    Refresh();
    return true;
}

void FFXMirrorStore::Refresh()
{
    if (Directory.Refresh() == FFXGenerationalSection::EChange::None) return;

    // Bot: A published directory is never written again, so it reads without a seqlock.
    const FFXSharedMemoryChannel& Listing = Directory.Current();
    const int32 EntryCount = static_cast<int32>(Listing.ReadUInt32(OffEntryCount));

    TPayloads Listed;
    for (int32 Entry = 0, At = OffEntries; Entry < EntryCount; ++Entry)
    {
        const int32 KeyLength = static_cast<int32>(Listing.ReadUInt32(At + EntryKeyLength));
        const FUtf8StringView Key(reinterpret_cast<const UTF8CHAR*>(Listing.BytesAt(At + EntryKey)), KeyLength);

        FPayload& Payload = Listed.Add(FString(Key));
        Payload.Id     = Listing.ReadUInt32(At + EntryPayloadId);
        Payload.Length = Listing.ReadUInt32(At + EntryLength);
        At += EntryKey + KeyLength;
    }

    Payloads = MoveTemp(Listed);
}

TArray<FString> FFXMirrorStore::GetKeys() const
{
    TArray<FString> Keys;
    Payloads.GetKeys(Keys);
    return Keys;
}

uint32 FFXMirrorStore::GetVersion(const FString& Key) const
{
    const FPayload* Payload = Payloads.Find(Key);
    return Payload ? Payload->Id : 0;
}

bool FFXMirrorStore::Copy(const FString& Key, TArray<uint8>& Out)
{
    if (CopyListed(Key, Out)) return true;

    // Bot: FFX frees a payload as it replaces it, so one that is gone has a successor in a newer directory.
    Refresh();
    return CopyListed(Key, Out);
}

bool FFXMirrorStore::CopyListed(const FString& Key, TArray<uint8>& Out) const
{
    const FPayload* Payload = Payloads.Find(Key);
    if (!Payload) return false;

    const int32 Length = static_cast<int32>(Payload->Length);
    FFXSharedMemoryChannel Section;
    if (!Section.OpenExisting(*FString::Printf(TEXT("%s_%u_p%u"), *Name, Directory.GetSession(), Payload->Id), Length)) return false;

    Out.SetNumUninitialized(Length);
    Section.ReadBytes(0, Out.GetData(), Length);
    return true;
}
