#include "FFXSkeletonLibrary.h"

#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSkeletonLibrary)

bool UFFXSkeletonLibrary::AddBone(USkeleton* Skeleton, FName Bone, FName Parent, const FTransform& Transform)
{
    if (!Skeleton) return false;
    const FReferenceSkeleton& Bones = Skeleton->GetReferenceSkeleton();
    const int32 ParentIndex = Bones.FindRawBoneIndex(Parent);
    if (ParentIndex == INDEX_NONE || Bones.FindRawBoneIndex(Bone) != INDEX_NONE) return false;

    USkeletalMesh* Carrier = NewObject<USkeletalMesh>(GetTransientPackage());
    FReferenceSkeleton WithBone = Bones;
    {
        FReferenceSkeletonModifier Modifier(WithBone, Skeleton);
        Modifier.Add(FMeshBoneInfo(Bone, Bone.ToString(), ParentIndex), Transform);
    }
    Carrier->SetRefSkeleton(WithBone);
    return Skeleton->MergeAllBonesToBoneTree(Carrier, false);
}
