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

// Finds every UE5 level standing in for one FFX room: the project's under /Game/FFX/Levels and each listed mod's under
// /<Mod>/FFX/Levels, matched by the room's name suffix (e.g. "_bsil05"). All of them stream in together.
class FFXRoomLevelDiscovery
{
public:
    static TArray<FFXRoomLevelAsset> Find(const FString& LevelNameSuffix);

    // Bot: Every listed room level, whatever its room.
    static TArray<FFXRoomLevelAsset> FindAll();

    static bool IsRoomLevel(const FString& PackageName);

    // Bot: Whether a room level stands in for the FFX room named like "map/bsil/bsil05": its name ends with "_bsil05".
    static bool IsLevelOfRoom(const FString& PackageName, const FString& FFXLevelName);

    static FString LevelsFolderOf(const FString& MountRoot);
};
