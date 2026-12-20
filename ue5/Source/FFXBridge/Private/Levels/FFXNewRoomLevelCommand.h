#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: Registers New FFX Room Level on the toolbar, the Tools menu and as ffx.NewRoomLevel: a window listing every FFX
// room, which makes the picked room's level in a mod and opens it.
namespace FFXNewRoomLevelCommand
{
    void Register();
    void Unregister();
}

#endif
