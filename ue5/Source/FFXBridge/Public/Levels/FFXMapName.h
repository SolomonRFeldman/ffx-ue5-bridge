#pragma once

#include "CoreMinimal.h"

// Bot: FFX's own names for its levels, "<kind>/<area>/<folder>", as "map/bsil/bsil05" and "btlmap/bsil/bsil05_a".
namespace FFXMapName
{
    bool ParseAreaAndFolder(const FString& LevelName, FString& OutArea, FString& OutFolder);
}
