#pragma once

#include "CoreMinimal.h"
#include "Levels/FFXRoomReplacementSummary.h"

// Bot: One UE5 level standing in for an FFX room, ranked by its mod's (or the project's) place in the load order.
struct FFXRoomLevelAsset
{
    FString PackageName;
    int32 Priority = 0;
    // Bot: Unset when the level hasn't been saved with a summary yet.
    TOptional<TArray<FFXRoomActorClaims>> Claims;
};

// Bot: Finds every UE5 level standing in for one FFX room: the project's under /Game/FFX/Levels and each listed mod's
// under /<Mod>/FFX/Levels, matched by the room's name suffix (e.g. "_bsil05"). All of them stream in together.
class FFXRoomLevelDiscovery
{
public:
    // Bot: The level every room streams under its own: the default lighting, FFX Room Lights.
    static constexpr const TCHAR* BaseLevelPackageName = TEXT("/Game/FFX/Levels/RoomBase");

    static TArray<FFXRoomLevelAsset> Find(const FString& LevelNameSuffix);

    // Bot: Every listed room level, whatever its room.
    static TArray<FFXRoomLevelAsset> FindAll();

    // Bot: The base level, empty when it is missing. Every lookup ranks it below the project's room levels and every mod's.
    static TArray<FFXRoomLevelAsset> FindBase();

    static bool IsRoomLevel(const FString& PackageName);

    // Bot: Whether a room level stands in for the FFX room named like "map/bsil/bsil05": its name ends with "_bsil05".
    static bool IsLevelOfRoom(const FString& PackageName, const FString& FFXLevelName);

    // Bot: The FFX room a level is named for: "Besaid_bsil05" is "map/bsil/bsil05", "Besaid_bsil05_a" is
    // "btlmap/bsil/bsil05_a". Empty when the name ends with no room.
    static FString FFXLevelNameOf(const FString& PackageName);

    static FString LevelsFolderOf(const FString& MountRoot);
};
