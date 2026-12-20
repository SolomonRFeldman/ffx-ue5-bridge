#include "CharacterAnimation/Pose/FFXPoseValidator.h"

#include "ReferenceSkeleton.h"

namespace
{
    const TCHAR* DescribeDefect(const FTransform& Bone)
    {
        if (Bone.ContainsNaN())             return TEXT("NaN");
        if (!Bone.IsRotationNormalized())   return TEXT("unnormalized rotation");
        if (Bone.GetScale3D().GetMin() < 0) return TEXT("negative scale");
        return nullptr;
    }
}

FString FFFXPoseValidator::FindInvalidBone(const TArray<FTransform>& Pose, const FReferenceSkeleton& Skeleton)
{
    for (int32 Index = 0; Index < Pose.Num(); ++Index)
    {
        if (const TCHAR* Defect = DescribeDefect(Pose[Index]))
        {
            const FName BoneName = Index < Skeleton.GetNum() ? Skeleton.GetBoneName(Index) : NAME_None;
            return FString::Printf(TEXT("bone %d '%s' has %s: %s (|q|=%f)"), Index, *BoneName.ToString(), Defect,
                                   *Pose[Index].ToString(), Pose[Index].GetRotation().Size());
        }
    }

    return FString();
}
