#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

TArray<int32> FFFXModelSkeleton::BindClip(uint16 ClipOwner, int32 ClipBoneCount) const
{
    TArray<int32> ClipBoneByJoint;
    ClipBoneByJoint.Init(INDEX_NONE, Joints.Num());
    const int32 Written = FMath::Min(ClipBoneCount, Joints.Num());

    if (ClipOwner == ModelId)
    {
        for (int32 Bone = 0; Bone < Written; ++Bone) ClipBoneByJoint[Bone] = Bone;
        return ClipBoneByJoint;
    }

    // Bot: Channels are applied in order, so of two that drive one joint the later wins.
    const FFFXClipRelation& Relation = *Relations.FindByPredicate([ClipOwner](const FFFXClipRelation& Found) { return Found.SourceModel == ClipOwner; });
    const int32 Related = FMath::Min(Written, Relation.JointByChannel.Num());
    for (int32 Channel = 0; Channel < Related; ++Channel)
    {
        const int32 Joint = Relation.JointByChannel[Channel];
        if (Joint != INDEX_NONE) ClipBoneByJoint[Joint] = Channel;
    }
    return ClipBoneByJoint;
}

TArray<uint16> FFFXModelSkeleton::ClipOwners() const
{
    TArray<uint16> Owners = { ModelId };
    for (const FFFXClipRelation& Relation : Relations) Owners.AddUnique(Relation.SourceModel);
    return Owners;
}

TArray<FMatrix> FFFXModelSkeleton::RestLocals() const
{
    TArray<FMatrix> Rest;
    Rest.Reserve(Joints.Num());
    for (const FFFXSkeletonJoint& Joint : Joints) Rest.Add(Joint.RestLocal);
    return Rest;
}
