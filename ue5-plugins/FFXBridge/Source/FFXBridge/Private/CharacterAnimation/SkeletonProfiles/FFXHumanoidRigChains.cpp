#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidRigChains.h"

namespace
{
    // Bot: Ring and pinky ride the middle finger bones, which party and NPC hands share.
    FFFXRigChains BuildHumanoidChains()
    {
        FFFXRigChains Rig;
        Rig.Pelvis = TEXT("ffx_pelvis");
        Rig.Chains = {
            { TEXT("Root"),  TEXT("ffx_root"),     TEXT("ffx_root") },
            { TEXT("Spine"), TEXT("ffx_spine_01"), TEXT("ffx_spine_02") },
            { TEXT("Neck"),  TEXT("ffx_neck_01"),  TEXT("ffx_neck_01") },
            { TEXT("Head"),  TEXT("ffx_head"),     TEXT("ffx_head") },
        };

        const TCHAR* const Sides[][2] = { { TEXT("Left"), TEXT("_l") }, { TEXT("Right"), TEXT("_r") } };
        for (const auto& [Side, Suffix] : Sides)
        {
            const auto Chain = [&](const TCHAR* Name, const TCHAR* Start, const TCHAR* End)
            {
                Rig.Chains.Add({ FName(FString(Side) + Name), FName(FString(Start) + Suffix), FName(FString(End) + Suffix) });
            };
            Chain(TEXT("Clavicle"), TEXT("ffx_clavicle"),  TEXT("ffx_clavicle"));
            Chain(TEXT("Arm"),      TEXT("ffx_upperarm"),  TEXT("ffx_hand"));
            Chain(TEXT("Leg"),      TEXT("ffx_thigh"),     TEXT("ffx_ball"));
            Chain(TEXT("Thumb"),    TEXT("ffx_thumb_01"),  TEXT("ffx_thumb_01"));
            Chain(TEXT("Index"),    TEXT("ffx_index_01"),  TEXT("ffx_index_02"));
            Chain(TEXT("Middle"),   TEXT("ffx_middle_01"), TEXT("ffx_middle_02"));
            Chain(TEXT("Ring"),     TEXT("ffx_middle_01"), TEXT("ffx_middle_02"));
            Chain(TEXT("Pinky"),    TEXT("ffx_middle_01"), TEXT("ffx_middle_02"));
        }
        return Rig;
    }
}

const FFFXRigChains& FFXHumanoidRigChains::Get()
{
    static const FFFXRigChains Rig = BuildHumanoidChains();
    return Rig;
}
