#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: Names a new room level so the level director finds it: <Area>_<folder> under /<Mod>/FFX/Levels/<Area>, battles
// in <Area>/Battle. Only the _<folder> suffix matters for matching; the rest is for people.
namespace FFXRoomLevelNaming
{
    // Bot: Empty when the room's name isn't "<kind>/<area>/<folder>".
    FString PackageName(const FString& MountRoot, const FString& FFXLevelName);

    // Bot: "bsil" -> "Besaid"; an area without a name stays its code.
    FString AreaName(const FString& AreaCode);
}

#endif
