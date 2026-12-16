#pragma once

#include "CoreMinimal.h"

// Bot: The bones the weapon grip works on, by Epic's standard skeleton names, which MetaHumans and the UE5 mannequins
// share. The weapon hand is the right, the off hand the left.
namespace FFXGripBones
{
    struct FArm
    {
        // Bot: "r" or "l", also the side of the FFX skeleton's matching ffx_ joints.
        const TCHAR* Side;
        FName UpperArm;
        FName LowerArm;
        FName Hand;
        FName Index;
        FName Pinky;
        // Bot: The last joints of the index, middle and little fingers.
        FName Fingertips[3];
    };

    inline const FArm& WeaponArm()
    {
        static const FArm Arm{ TEXT("r"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), TEXT("index_01_r"), TEXT("pinky_01_r"),
                                { TEXT("index_03_r"), TEXT("middle_03_r"), TEXT("pinky_03_r") } };
        return Arm;
    }

    // Bot: The bone right under the weapon hand that the weapon rides; the FFX Pose node moves it as FFX moves its weapon.
    inline const FName& WeaponBone()
    {
        static const FName Bone(TEXT("weapon_r"));
        return Bone;
    }

    inline const FArm& OffArm()
    {
        static const FArm Arm{ TEXT("l"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("index_01_l"), TEXT("pinky_01_l"),
                                { TEXT("index_03_l"), TEXT("middle_03_l"), TEXT("pinky_03_l") } };
        return Arm;
    }
}
