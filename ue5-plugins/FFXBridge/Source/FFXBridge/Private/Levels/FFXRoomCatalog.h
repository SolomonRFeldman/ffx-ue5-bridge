#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: Every room and battle map FFX has, by FFX's own name ("map/bsil/bsil05", "btlmap/bsil/bsil05_a"), read from the
// file table of the installed game's FFX_Data.vbf, so it needs no running FFX.
namespace FFXRoomCatalog
{
    // Bot: Rooms, then battle maps, each sorted; empty with OutProblem set when the archive can't be found or read.
    TArray<FString> Read(FString& OutProblem);
}

#endif
