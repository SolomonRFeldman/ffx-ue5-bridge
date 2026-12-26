#pragma once

#include "CoreMinimal.h"

// Bot: Reads files out of the installed game's FFX_Data.vbf by their full name in it, in lowercase, such as
// "ffx_data/gamedata/ps3data/menu/d3d11/pad_icon.dds.phyre".
class FFXDataArchive
{
public:
    // Bot: Null, with the reason logged, when the archive can't be opened or isn't one.
    static TUniquePtr<FFXDataArchive> Open(const FString& Path);

    // Bot: False, with the reason logged, when the archive has no such file or can't give it whole.
    bool Read(const FString& Name, TArray64<uint8>& OutBytes) const;

    // Bot: As Read, but only Length bytes from Start on, for a file too large to load.
    bool ReadPart(const FString& Name, int64 Start, int64 Length, TArray64<uint8>& OutBytes) const;

private:
    struct FNameHash
    {
        uint8 Md5[16];
    };

    struct FEntry
    {
        uint32 FirstBlock;
        uint32 Unknown;
        uint64 Size;
        uint64 Offset;
        uint64 NameOffset;
    };

    FFXDataArchive(TUniquePtr<FArchive> InFile, TArray64<uint8> InHeader) : File(MoveTemp(InFile)), Header(MoveTemp(InHeader)) {}

    bool LocateTables();
    const FEntry* Find(const FString& Name) const;
    bool ReadFound(const FString& Name, const FEntry* Entry, int64 Start, TOptional<int64> Length, TArray64<uint8>& OutBytes) const;
    bool ReadBlocks(const FEntry& Entry, int64 Start, int64 Length, TArray64<uint8>& OutBytes) const;
    int64 StoredLength(int64 Block) const;

    TUniquePtr<FArchive> File;
    // Bot: Holds the three tables the views below point into.
    TArray64<uint8> Header;
    TConstArrayView64<FNameHash> NameHashes;
    TConstArrayView64<FEntry> Entries;
    // Bot: Each block's stored size, 0 for a full block stored as it is.
    TConstArrayView64<uint16> BlockSizes;
};
