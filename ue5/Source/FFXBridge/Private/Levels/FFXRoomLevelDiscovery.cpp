#include "Levels/FFXRoomLevelDiscovery.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/World.h"
#include "Internationalization/Regex.h"
#include "Misc/PackageName.h"
#include "Mods/FFXModLoadOrder.h"

namespace
{
    // Bot: The base ranks below the project's room levels and every mod's, so any of them can claim its actors.
    constexpr int32 BasePriority = FFXModLoadOrder::ProjectPriority - 1;

    TArray<FFXRoomLevelAsset> FindMatching(TFunctionRef<bool(const FAssetData&)> Matches)
    {
        const FFXModLoadOrder LoadOrder = FFXModLoadOrder::Read();

        TArray<FAssetData> Worlds;
        IAssetRegistry::GetChecked().GetAssetsByClass(UWorld::StaticClass()->GetClassPathName(), Worlds);

        TArray<FFXRoomLevelAsset> Levels;
        for (const FAssetData& World : Worlds)
        {
            const FString PackageName = World.PackageName.ToString();
            if (!Matches(World) || !FFXRoomLevelDiscovery::IsRoomLevel(PackageName)) continue;

            const TOptional<int32> Priority = LoadOrder.PriorityOfPackage(PackageName);
            if (!Priority) continue;

            const bool bBase = PackageName == FFXRoomLevelDiscovery::BaseLevelPackageName;
            Levels.Add({ PackageName, bBase ? BasePriority : *Priority, FFXRoomReplacementSummary::Read(World) });
        }
        return Levels;
    }
}

TArray<FFXRoomLevelAsset> FFXRoomLevelDiscovery::Find(const FString& LevelNameSuffix)
{
    return FindMatching([&LevelNameSuffix](const FAssetData& World) { return World.AssetName.ToString().EndsWith(LevelNameSuffix); });
}

TArray<FFXRoomLevelAsset> FFXRoomLevelDiscovery::FindAll()
{
    return FindMatching([](const FAssetData&) { return true; });
}

TArray<FFXRoomLevelAsset> FFXRoomLevelDiscovery::FindBase()
{
    return FindMatching([](const FAssetData& World) { return World.PackageName.ToString() == BaseLevelPackageName; });
}

bool FFXRoomLevelDiscovery::IsRoomLevel(const FString& PackageName)
{
    return PackageName.StartsWith(LevelsFolderOf(FFXModLoadOrder::MountRootOf(PackageName)) + TEXT("/"));
}

bool FFXRoomLevelDiscovery::IsLevelOfRoom(const FString& PackageName, const FString& FFXLevelName)
{
    int32 Slash = INDEX_NONE;
    const FString RoomFolder = FFXLevelName.FindLastChar(TEXT('/'), Slash) ? FFXLevelName.RightChop(Slash + 1) : FFXLevelName;
    return FPackageName::GetShortName(PackageName).EndsWith(TEXT("_") + RoomFolder);
}

FString FFXRoomLevelDiscovery::FFXLevelNameOf(const FString& PackageName)
{
    // Bot: Folders are <area(4)><nn> with an optional battle-arena suffix: bsil05, bsil05_a.
    const FRegexPattern FolderPattern(TEXT("_([a-z]{4}[0-9]{2}(?:_[a-z0-9]+)?)$"));
    FRegexMatcher Matcher(FolderPattern, FPackageName::GetShortName(PackageName).ToLower());
    if (!Matcher.FindNext()) return FString();

    const FString Folder = Matcher.GetCaptureGroup(1);
    const TCHAR* Kind = Folder.Contains(TEXT("_")) ? TEXT("btlmap") : TEXT("map");
    return FString::Printf(TEXT("%s/%s/%s"), Kind, *Folder.Left(4), *Folder);
}

FString FFXRoomLevelDiscovery::LevelsFolderOf(const FString& MountRoot)
{
    return FString::Printf(TEXT("/%s/FFX/Levels"), *MountRoot);
}
