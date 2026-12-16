#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"

#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXReferenceStance.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"

namespace
{
    bool IsJointOrNone(int32 Joint, int32 FfxJointCount)
    {
        return Joint == INDEX_NONE || (Joint >= 0 && Joint < FfxJointCount);
    }
}

bool FFFXSourceSkeleton::Build(const UFFXSkeletonProfile& Profile, const FFFXModelSkeleton& Model, const FFFXReferenceStance& Reference, FFFXSourceSkeleton& Out,
                               FString& Error)
{
    Out.Bones.Reset();
    if (!Profile.BuildSkeleton(Model, Out, Error) || !Out.Validate(Model.Joints.Num(), Error)
        || (Reference.IsSet() && !Profile.ConformToReference(Out, Model.ModelId, Reference.Measurement, Error)))
    {
        Error = FString::Printf(TEXT("the %s skeleton profile: %s"), *Profile.GetProfileName(), *Error);
        return false;
    }
    Out.StandOnFloor(Model);
    return true;
}

bool FFFXSourceSkeleton::Validate(int32 FfxJointCount, FString& Error) const
{
    if (Bones.IsEmpty())
    {
        Error = TEXT("the source skeleton has no bones");
        return false;
    }

    TSet<FName> Names;
    int32 RootCount = 0;
    for (int32 Index = 0; Index < Bones.Num(); ++Index)
    {
        const FFFXSourceBone& Bone = Bones[Index];
        const FString BoneLabel = FString::Printf(TEXT("bone %d (%s)"), Index, *Bone.Name.ToString());

        if (Bone.Name.IsNone())
        {
            Error = FString::Printf(TEXT("bone %d has no name"), Index);
            return false;
        }
        bool bDuplicate = false;
        Names.Add(Bone.Name, &bDuplicate);
        if (bDuplicate)
        {
            Error = FString::Printf(TEXT("%s: another bone has that name"), *BoneLabel);
            return false;
        }

        if (Bone.ParentIndex == INDEX_NONE) ++RootCount;
        else if (Bone.ParentIndex < 0 || Bone.ParentIndex >= Index)
        {
            Error = FString::Printf(TEXT("%s has parent %d; parents must precede children"), *BoneLabel, Bone.ParentIndex);
            return false;
        }

        if (!IsJointOrNone(Bone.Joint, FfxJointCount) || !IsJointOrNone(Bone.PositionJoint, FfxJointCount) || !IsJointOrNone(Bone.RotationJoint, FfxJointCount))
        {
            Error = FString::Printf(TEXT("%s follows a joint the model's %d joints do not have"), *BoneLabel, FfxJointCount);
            return false;
        }
        if (Bone.Joint == INDEX_NONE && (Bone.PositionJoint != INDEX_NONE || Bone.RotationJoint != INDEX_NONE))
        {
            Error = FString::Printf(TEXT("%s takes a position or rotation joint but follows no joint"), *BoneLabel);
            return false;
        }
    }

    if (RootCount != 1)
    {
        Error = FString::Printf(TEXT("expected exactly one root bone, found %d"), RootCount);
        return false;
    }
    return true;
}

void FFFXSourceSkeleton::StandOnFloor(const FFFXModelSkeleton& Model)
{
    TArray<FTransform> Component;
    Component.SetNum(Bones.Num());
    double Lowest = TNumericLimits<double>::Max();
    for (int32 Index = 0; Index < Bones.Num(); ++Index)
    {
        const FFFXSourceBone& Bone = Bones[Index];
        Component[Index] = Bone.ParentIndex != INDEX_NONE ? Bone.RestLocal * Component[Bone.ParentIndex] : Bone.RestLocal;
        if (Bone.Joint != INDEX_NONE && Model.Joints[Bone.Joint].bInSkinnedMesh) Lowest = FMath::Min(Lowest, Component[Index].GetLocation().Z);
    }
    if (Lowest == TNumericLimits<double>::Max()) return;

    // Bot: A root at the feet rather than at the hips is on the floor; Lulu's skirt joints hang 13.5 cm below hers.
    const double Root  = Component[0].GetLocation().Z;
    const int32 Pelvis = FindBone(TEXT("ffx_pelvis"));
    if (Pelvis != INDEX_NONE && Component[Pelvis].GetLocation().Z - Root > Root - Lowest) Lowest = FMath::Max(Lowest, Root);

    // Bot: Validate leaves one root, the first bone; every other bone rests relative to it.
    Bones[0].RestLocal.AddToTranslation(FVector(0.0, 0.0, -Lowest));
}

int32 FFFXSourceSkeleton::FindBone(FName Name) const
{
    return Bones.IndexOfByPredicate([Name](const FFFXSourceBone& Bone) { return Bone.Name == Name; });
}

TArray<FFFXRuntimeJoint> FFFXSourceSkeleton::RuntimeJoints() const
{
    TArray<FFFXRuntimeJoint> Joints;
    Joints.Reserve(Bones.Num());
    for (const FFFXSourceBone& Bone : Bones) Joints.Add({ Bone.Name, Bone.ParentIndex, Bone.RestLocal });
    return Joints;
}
