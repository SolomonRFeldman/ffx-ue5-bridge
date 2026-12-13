#include "CharacterAnimation/Transport/FFXMirrorStore.h"

namespace
{
    constexpr uint32 MirrorStoreLayoutVersion = 2;

    constexpr int32 OffEntryCount = 0;
    constexpr int32 OffEntries    = 16;

    constexpr int32 EntryStride      = 64;
    constexpr int32 EntryPayloadId   = 0;
    constexpr int32 EntryLength      = 4;
    constexpr int32 EntryKeyLength   = 8;
    constexpr int32 EntryKey         = 9;
    constexpr int32 EntryKeyCapacity = EntryStride - EntryKey;
}

FFXMirrorStore::FFXMirrorStore(const TCHAR* InName)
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

bool FFXMirrorStore::Refresh()
{
    const FFXGenerationalSection::EChange Change = Directory.Refresh();
    if (Change == FFXGenerationalSection::EChange::None) return false;

    // Bot: A published directory is never written again, so it reads without a seqlock.
    const FFXSharedMemoryChannel& Listing = Directory.Current();
    const int32 EntryCount = static_cast<int32>(Listing.ReadUInt32(OffEntryCount));

    TMap<FString, FPayload> Listed;
    for (int32 Entry = 0; Entry < EntryCount; ++Entry)
    {
        const int32 At = OffEntries + Entry * EntryStride;

        const int32 KeyLength = FMath::Min<int32>(Listing.ReadByte(At + EntryKeyLength), EntryKeyCapacity);
        ANSICHAR Key[EntryKeyCapacity + 1] = {};
        Listing.ReadBytes(At + EntryKey, reinterpret_cast<uint8*>(Key), KeyLength);

        FPayload& Payload = Listed.Add(FString(ANSI_TO_TCHAR(Key)));
        Payload.Id     = Listing.ReadUInt32(At + EntryPayloadId);
        Payload.Length = Listing.ReadUInt32(At + EntryLength);
    }

    // Bot: After a game restart every key has left, even one listed again under the same payload id.
    const bool bRestarted = Change == FFXGenerationalSection::EChange::NewSession;
    for (const TPair<FString, FPayload>& Known : Payloads)
    {
        const FPayload* Now = Listed.Find(Known.Key);
        if (bRestarted || !Now || Now->Id != Known.Value.Id) Left.Add(Known.Key);
    }
    Payloads = MoveTemp(Listed);
    return true;
}

TArray<FString> FFXMirrorStore::GetKeys() const
{
    TArray<FString> Keys;
    Payloads.GetKeys(Keys);
    return Keys;
}

bool FFXMirrorStore::Locate(const FString& Key, FString& OutSectionName, int32& OutLength) const
{
    const FPayload* Payload = Payloads.Find(Key);
    if (!Payload) return false;

    OutSectionName = FString::Printf(TEXT("%s_%u_p%u"), Name, Directory.GetSession(), Payload->Id);
    OutLength      = static_cast<int32>(Payload->Length);
    return true;
}

TArray<FString> FFXMirrorStore::TakeLeft()
{
    return MoveTemp(Left);
}

bool FFXMirrorStore::Copy(const FString& Key, TArray<uint8>& Out)
{
    if (!Payloads.Contains(Key)) Refresh();

    FString SectionName;
    int32   Length = 0;
    return Locate(Key, SectionName, Length) && ReadSection(SectionName, Length, Out);
}

bool FFXMirrorStore::ReadSection(const FString& SectionName, int32 Length, TArray<uint8>& Out)
{
    FFXSharedMemoryChannel Section;
    if (!Section.OpenExisting(*SectionName, Length)) return false;

    Out.SetNumUninitialized(Length);
    Section.ReadBytes(0, Out.GetData(), Length);
    return true;
}
