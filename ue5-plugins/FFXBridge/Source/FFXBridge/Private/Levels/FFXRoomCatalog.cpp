#include "Levels/FFXRoomCatalog.h"

#if WITH_EDITOR

#include "FFXBridgeSettings.h"
#include "GameLaunch/FFXInstallLocator.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

namespace
{
    constexpr uint32 ArchiveMagic = 0x4B595253; // Bot: "SRYK", little endian.
    const ANSICHAR RoomFilePrefix[] = "ffx_data/gamedata/ps3data/";
    constexpr int32 RoomFilePrefixLength = UE_ARRAY_COUNT(RoomFilePrefix) - 1;

    // Bot: Reads a name part up to its '/', and steps past the '/'.
    bool ReadPart(const ANSICHAR*& Cursor, const ANSICHAR* End, FString& OutPart)
    {
        const ANSICHAR* Start = Cursor;
        while (Cursor < End && (FCharAnsi::IsAlnum(*Cursor) || *Cursor == '_')) ++Cursor;
        if (Cursor == End || *Cursor != '/' || Cursor == Start) return false;
        OutPart = FString::ConstructFromPtrSize(Start, Cursor - Start);
        ++Cursor;
        return true;
    }

    // Bot: The header holds every file's full path as text; rooms are the folders under map/ and btlmap/.
    TArray<FString> RoomsIn(const TArray<uint8>& Header)
    {
        const ANSICHAR* const Begin = reinterpret_cast<const ANSICHAR*>(Header.GetData());
        const ANSICHAR* const End = Begin + Header.Num();

        TSet<FString> Rooms;
        for (const ANSICHAR* Cursor = Begin; Cursor + RoomFilePrefixLength < End; ++Cursor)
        {
            if (FCStringAnsi::Strncmp(Cursor, RoomFilePrefix, RoomFilePrefixLength) != 0) continue;

            const ANSICHAR* Name = Cursor + RoomFilePrefixLength;
            FString Kind, Area, Folder;
            if (ReadPart(Name, End, Kind) && (Kind == TEXT("map") || Kind == TEXT("btlmap")) && ReadPart(Name, End, Area) && ReadPart(Name, End, Folder))
                Rooms.Add(Kind / Area / Folder);
            Cursor = Name - 1;
        }

        TArray<FString> Sorted = Rooms.Array();
        Sorted.Sort([](const FString& A, const FString& B)
        {
            const bool bBattleA = A.StartsWith(TEXT("btlmap/"));
            const bool bBattleB = B.StartsWith(TEXT("btlmap/"));
            return bBattleA != bBattleB ? bBattleB : A < B;
        });
        return Sorted;
    }
}

TArray<FString> FFXRoomCatalog::Read(FString& OutProblem)
{
    const TOptional<FString> GameDirectory = FFXInstallLocator::Locate(GetDefault<UFFXBridgeSettings>()->GameDirectory.Path);
    if (!GameDirectory)
    {
        OutProblem = TEXT("FINAL FANTASY X/X-2 HD Remaster wasn't found, so its rooms can't be listed. Set FFXBridge's game directory.");
        return {};
    }

    const FString ArchivePath = FPaths::Combine(*GameDirectory, TEXT("data"), TEXT("FFX_Data.vbf"));
    const TUniquePtr<FArchive> Archive(IFileManager::Get().CreateFileReader(*ArchivePath));
    if (!Archive)
    {
        OutProblem = FString::Printf(TEXT("Couldn't open %s to list FFX's rooms."), *ArchivePath);
        return {};
    }

    uint32 Magic = 0, HeaderLength = 0;
    *Archive << Magic << HeaderLength;
    if (Magic != ArchiveMagic || HeaderLength > Archive->TotalSize())
    {
        OutProblem = FString::Printf(TEXT("%s isn't an FFX data archive this editor can read."), *ArchivePath);
        return {};
    }

    TArray<uint8> Header;
    Header.SetNumUninitialized(HeaderLength);
    Archive->Seek(0);
    Archive->Serialize(Header.GetData(), HeaderLength);

    TArray<FString> Rooms = RoomsIn(Header);
    if (Rooms.IsEmpty()) OutProblem = FString::Printf(TEXT("%s names no rooms."), *ArchivePath);
    return Rooms;
}

#endif
