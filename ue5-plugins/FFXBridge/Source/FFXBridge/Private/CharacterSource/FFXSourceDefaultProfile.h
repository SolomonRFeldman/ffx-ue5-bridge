#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Templates/SubclassOf.h"

class UFFXSkeletonProfile;

// Bot: The profile a model mounts on until one is picked: Doll for Lulu's dolls, Humanoid for party and
// NPC models and the monsters and shared skeletons it labels, FFX for everything else.
namespace FFXSourceDefaultProfile
{
    TSubclassOf<UFFXSkeletonProfile> For(const FString& ModelPath);
}

#endif
