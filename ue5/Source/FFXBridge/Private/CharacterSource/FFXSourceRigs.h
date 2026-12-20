#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: Keeps FFX's poses out of IK rigs built on a source library mesh (preview mesh under /Game/FFXSource).
// Such a rig is saved with only its skeleton's bone names and parents, and gets the poses back from the
// mesh while it is mounted: on load, after each library refresh and after each save.
namespace FFXSourceRigs
{
    void Register();
    void Unregister();
}

#endif
