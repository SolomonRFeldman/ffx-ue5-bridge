#include "CharacterAnimation/SkeletonProfiles/FFXVanillaSkeletonProfile.h"

#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXVanillaSkeletonProfile)

bool UFFXVanillaSkeletonProfile::BuildSkeleton(const FFFXModelSkeleton& Model, FFFXSourceSkeleton& Out, FString& Error) const
{
    const TArray<FFFXSkeletonJoint>& FfxJoints = Model.Joints;
    const TArray<FMatrix> World = FFFXSkeletonFile::BindWorldPoses(FfxJoints);

    Out.Bones.Reserve(FfxJoints.Num());
    for (int32 Joint = 0; Joint < FfxJoints.Num(); ++Joint)
    {
        const int32 Parent = FfxJoints[Joint].ParentIndex;
        const FTransform ComponentPose = FFXModelBasis::ToUnreal(World[Joint]);

        FFFXSourceBone& Bone = Out.Bones.AddDefaulted_GetRef();
        Bone.Name        = FName(FfxJoints[Joint].Name);
        Bone.ParentIndex = Parent;
        Bone.RestLocal   = Parent != INDEX_NONE ? ComponentPose.GetRelativeTransform(FFXModelBasis::ToUnreal(World[Parent])) : ComponentPose;
        Bone.Joint       = Joint;
    }
    return true;
}
