#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: The read-only /Game/FFXSource library: each mounted, dumped model's mesh on its profile's skeleton
// and its clips, generated in memory whenever the dumps or mounts change. The folder refuses saves.
namespace FFXSourceLibrary
{
    void Register();
    void Unregister();

    FSimpleMulticastDelegate& OnRefreshed();
}

#endif
