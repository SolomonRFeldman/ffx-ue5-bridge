#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class FFXLevelExtractClient;

// Bot: The import flow behind the toolbar button: request a room from the running game, parse the
// payload, spawn proxies, and surface the outcome as an editor notification.
namespace FFXLevelProxyImport
{
    // Bot: Room is "<kind>/<area>/<folder>", e.g. "map/bsil/bsil05".
    void RequestAndImport(FFXLevelExtractClient& Client, const FString& Room);

    // Bot: Derives the room from the editor's current level, whose asset name ends with _<folder>
    // ("Besaid_bsil05"). Empty if no room name is recognisable.
    FString RoomFromEditorWorld(UWorld* World);
}

#endif
