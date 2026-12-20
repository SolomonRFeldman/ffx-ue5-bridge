#include "ActorReplacement/FFXRetargetSourceCheck.h"

#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"
#include "Retargeter/IKRetargeter.h"
#include "Rig/IKRigDefinition.h"

namespace
{
    bool IsAtOrBelow(const FFFXSourceSkeleton& Skeleton, int32 Bone, int32 Ancestor)
    {
        for (; Bone != INDEX_NONE; Bone = Skeleton.Bones[Bone].ParentIndex)
        {
            if (Bone == Ancestor) return true;
        }
        return false;
    }
}

TArray<FString> FFXRetargetSourceCheck::FindProblems(const UIKRetargeter& Retargeter, const FFFXSourceSkeleton& Skeleton)
{
    TArray<FString> Problems;
    const UIKRigDefinition* Rig = Retargeter.GetIKRig(ERetargetSourceOrTarget::Source);
    if (!Rig)
    {
        Problems.Add(FString::Printf(TEXT("%s has no source IK Rig"), *Retargeter.GetName()));
        return Problems;
    }

    const FName Root = Rig->GetPelvis();
    if (!Root.IsNone() && Skeleton.FindBone(Root) == INDEX_NONE)
    {
        Problems.Add(FString::Printf(TEXT("%s's retarget root %s isn't in the source skeleton"), *Rig->GetName(), *Root.ToString()));
    }

    for (const FBoneChain& Chain : Rig->GetRetargetChains())
    {
        const FName StartName = Chain.StartBone.BoneName;
        const FName EndName   = Chain.EndBone.BoneName;
        const int32 Start = Skeleton.FindBone(StartName);
        const int32 End   = Skeleton.FindBone(EndName);

        TArray<FString> Missing;
        if (Start == INDEX_NONE) Missing.Add(StartName.ToString());
        if (End == INDEX_NONE && EndName != StartName) Missing.Add(EndName.ToString());

        if (!Missing.IsEmpty())
        {
            Problems.Add(FString::Printf(TEXT("%s's chain %s needs %s, which the source skeleton doesn't have"), *Rig->GetName(), *Chain.ChainName.ToString(), *FString::Join(Missing, TEXT(" and "))));
        }
        else if (!IsAtOrBelow(Skeleton, End, Start))
        {
            Problems.Add(FString::Printf(TEXT("%s's chain %s ends at %s, which isn't below its start %s in the source skeleton"),
                                         *Rig->GetName(), *Chain.ChainName.ToString(), *EndName.ToString(), *StartName.ToString()));
        }
    }
    return Problems;
}
