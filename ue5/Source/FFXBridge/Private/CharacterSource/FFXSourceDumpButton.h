#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: The level editor toolbar button that asks the running game to dump its source content to the
// mod's extract folder, with a progress toast. The source library picks the files up on its own.
namespace FFXSourceDumpButton
{
    void Register();
    void Unregister();
}

#endif
