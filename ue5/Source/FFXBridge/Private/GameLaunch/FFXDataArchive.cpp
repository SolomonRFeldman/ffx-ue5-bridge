#include "GameLaunch/FFXDataArchive.h"

#include "HAL/FileManager.h"
#include "Misc/Compression.h"
#include "Misc/SecureHash.h"

namespace
{
    constexpr uint32 DataArchiveMagic = 0x4B595253; // Bot: "SRYK", little endian.
    constexpr int64 CountsLength = 16;
    constexpr int64 BlockLength = 65536;

    void LogUnreadable(const FString& Name, bool bPresent)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: FFX's data archive %s %s."), bPresent ? TEXT("is damaged at") : TEXT("has no"), *Name);
    }
}

TUniquePtr<FFXDataArchive> FFXDataArchive::Open(const FString& Path)
{
    TUniquePtr<FArchive> File(IFileManager::Get().CreateFileReader(*Path));
    if (!File)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: couldn't open FFX's data archive, %s."), *Path);
        return nullptr;
    }

    uint32 Magic = 0, HeaderLength = 0;
    *File << Magic << HeaderLength;
    if (Magic == DataArchiveMagic && HeaderLength >= CountsLength && HeaderLength <= File->TotalSize())
    {
        TArray64<uint8> Header;
        Header.SetNumUninitialized(HeaderLength);
        File->Seek(0);
        File->Serialize(Header.GetData(), HeaderLength);
        TUniquePtr<FFXDataArchive> Archive(new FFXDataArchive(MoveTemp(File), MoveTemp(Header)));
        if (!Archive->File->IsError() && Archive->LocateTables()) return Archive;
    }
    UE_LOG(LogTemp, Error, TEXT("FFXBridge: %s isn't an FFX data archive this can read."), *Path);
    return nullptr;
}

bool FFXDataArchive::LocateTables()
{
    const uint64 Count = *reinterpret_cast<const uint64*>(Header.GetData() + 8);
    if (Count > static_cast<uint64>(Header.Num()) / (sizeof(FNameHash) + sizeof(FEntry))) return false;

    const int64 EntriesAt = CountsLength + Count * sizeof(FNameHash);
    const int64 NamesAt = EntriesAt + Count * sizeof(FEntry);
    if (NamesAt + static_cast<int64>(sizeof(uint32)) > Header.Num()) return false;

    const int64 BlocksAt = NamesAt + *reinterpret_cast<const uint32*>(Header.GetData() + NamesAt);
    if (BlocksAt > Header.Num()) return false;

    NameHashes = {reinterpret_cast<const FNameHash*>(Header.GetData() + CountsLength), static_cast<int64>(Count)};
    Entries = {reinterpret_cast<const FEntry*>(Header.GetData() + EntriesAt), static_cast<int64>(Count)};
    BlockSizes = {reinterpret_cast<const uint16*>(Header.GetData() + BlocksAt), (Header.Num() - BlocksAt) / static_cast<int64>(sizeof(uint16))};
    return true;
}

const FFXDataArchive::FEntry* FFXDataArchive::Find(const FString& Name) const
{
    const auto Ansi = StringCast<ANSICHAR>(*Name);
    FNameHash Hash;
    FMD5 Md5;
    Md5.Update(reinterpret_cast<const uint8*>(Ansi.Get()), Ansi.Length());
    Md5.Final(Hash.Md5);

    for (int64 Index = 0; Index < NameHashes.Num(); ++Index)
    {
        if (FMemory::Memcmp(NameHashes[Index].Md5, Hash.Md5, sizeof(Hash.Md5)) == 0) return &Entries[Index];
    }
    return nullptr;
}

bool FFXDataArchive::Read(const FString& Name, TArray64<uint8>& OutBytes) const
{
    const FEntry* Entry = Find(Name);
    if (Entry && ReadBlocks(*Entry, 0, Entry->Size, OutBytes)) return true;

    LogUnreadable(Name, Entry != nullptr);
    return false;
}

bool FFXDataArchive::ReadPart(const FString& Name, int64 Start, int64 Length, TArray64<uint8>& OutBytes) const
{
    const FEntry* Entry = Find(Name);
    if (Entry && ReadBlocks(*Entry, Start, Length, OutBytes)) return true;

    LogUnreadable(Name, Entry != nullptr);
    return false;
}

bool FFXDataArchive::ReadBlocks(const FEntry& Entry, int64 Start, int64 Length, TArray64<uint8>& OutBytes) const
{
    const int64 FileLength = Entry.Size;
    const int64 BlockCount = FMath::DivideAndRoundUp<int64>(FileLength, BlockLength);
    if (Entry.Offset > static_cast<uint64>(File->TotalSize()) || Entry.FirstBlock + BlockCount > BlockSizes.Num()) return false;
    if (Start < 0 || Length < 0 || Start > FileLength - Length) return false;

    const int64 FirstBlock = Start / BlockLength;
    const int64 EndBlock = FMath::DivideAndRoundUp<int64>(Start + Length, BlockLength);
    int64 StoredAt = Entry.Offset;
    for (int64 Block = 0; Block < FirstBlock; ++Block) StoredAt += StoredLength(Entry.FirstBlock + Block);

    const int64 BlocksStart = FirstBlock * BlockLength;
    OutBytes.SetNumUninitialized(FMath::Min(EndBlock * BlockLength, FileLength) - BlocksStart);
    File->Seek(StoredAt);
    TArray<uint8> Stored;
    for (int64 Block = FirstBlock; Block < EndBlock; ++Block)
    {
        uint8* const Out = OutBytes.GetData() + Block * BlockLength - BlocksStart;
        const int64 OutLength = FMath::Min<int64>(BlockLength, FileLength - Block * BlockLength);
        const int64 InLength = StoredLength(Entry.FirstBlock + Block);
        // Bot: A block that wouldn't shrink is stored as it is.
        if (InLength == OutLength)
        {
            File->Serialize(Out, OutLength);
            continue;
        }
        Stored.SetNumUninitialized(InLength);
        File->Serialize(Stored.GetData(), InLength);
        if (File->IsError() || !FCompression::UncompressMemory(NAME_Zlib, Out, OutLength, Stored.GetData(), InLength)) return false;
    }
    OutBytes.RemoveAt(0, Start - BlocksStart);
    OutBytes.SetNum(Length);
    return !File->IsError();
}

int64 FFXDataArchive::StoredLength(int64 Block) const
{
    return BlockSizes[Block] == 0 ? BlockLength : BlockSizes[Block];
}
