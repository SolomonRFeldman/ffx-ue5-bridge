#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/SkeletonProfiles/FFXRigChains.h"

// Bot: The canonical humanoid bones' chains, as IK_FFX_Humanoid has them. Every profile building that
// skeleton (Humanoid, Doll) returns them.
namespace FFXHumanoidRigChains
{
    FFXBRIDGE_API const FFFXRigChains& Get();
}
