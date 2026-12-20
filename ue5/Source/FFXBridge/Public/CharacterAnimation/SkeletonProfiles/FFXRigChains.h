#pragma once

#include "CoreMinimal.h"

// Bot: One IK rig retarget chain, from its Start bone down to its End bone.
struct FFFXRigChain
{
    FName Name;
    FName Start;
    FName End;
};

// Bot: What an IK rig on a skeleton profile's skeleton retargets from: the pelvis (its retarget root) and
// the chains, as UFFXSkeletonProfile::GetRigChains returns them.
struct FFFXRigChains
{
    FName Pelvis;
    TArray<FFFXRigChain> Chains;
};
