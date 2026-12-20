#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: Registers the FFX Rooms tab, its toolbar and Tools menu entries and the ffx.Rooms console command, and the room
// preview behind it, which runs whether or not the tab is open.
namespace FFXRoomPreviewTab
{
    void Register();
    void Unregister();
}

#endif
