#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: Content Browser right-click on an FFX source mesh: "Create IK Rig" makes an IK rig previewing it,
// with its mounted profile's pelvis and chains (GetRigChains), in a folder the user picks
// outside /Game/FFXSource, which hides the engine's own Create menu.
namespace FFXSourceMeshActions
{
    void Register();
    void Unregister();
}

#endif
