#pragma once

#include "CharacterAnimation/SkeletonProfiles/FFXLabelledSkeletonBuilder.h"

// Bot: The bones filling the spine chain out one-to-one with the MetaHuman's. FFX first bends about 15 cm above the hips
// and the MetaHuman's spine_01 sits at 5, so spine_01 stays with the hips, spine_02 takes half of that bend and spine_03
// all of it.
namespace FFXHumanoidSpineFillers
{
    inline constexpr const TCHAR* Hips = TEXT("ffx_spine_hips");
    inline constexpr const TCHAR* Half = TEXT("ffx_spine_half");

    inline TArray<FFFXLabelledSkeletonBuilder::FFiller> Above(FName Bone)
    {
        if (Bone != TEXT("ffx_spine_01")) return {};
        return { { Hips }, { Half, true } };
    }
}
