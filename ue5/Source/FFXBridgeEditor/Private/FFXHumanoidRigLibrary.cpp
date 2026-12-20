#include "FFXHumanoidRigLibrary.h"

#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidRigChains.h"
#include "Rig/IKRigDefinition.h"
#include "Rig/IKRigSkeleton.h"
#include "RigEditor/IKRigController.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXHumanoidRigLibrary)

namespace
{
    // Bot: The bones the chains name, each chain's end under its start. The retargeter walks the real mesh's bones, so
    // the rig needs only their names, which its controller checks chains against.
    FIKRigInputSkeleton NamedBones(const FFFXRigChains& Chains)
    {
        FIKRigInputSkeleton Skeleton;
        Skeleton.SkeletalMesh = nullptr;
        const auto Add = [&Skeleton](FName Bone, int32 Parent)
        {
            const int32 Existing = Skeleton.BoneNames.Find(Bone);
            if (Existing != INDEX_NONE) return Existing;
            Skeleton.ParentIndices.Add(Parent);
            Skeleton.LocalRefPose.Add(FTransform::Identity);
            return Skeleton.BoneNames.Add(Bone);
        };

        const int32 Root = Add(Chains.Chains[0].Start, INDEX_NONE);
        Add(Chains.Pelvis, Root);
        for (const FFFXRigChain& Chain : Chains.Chains) Add(Chain.End, Add(Chain.Start, Root));
        return Skeleton;
    }

    // Bot: The rig's skeleton is private, and its controller only fills it from a mesh.
    FIKRigSkeleton& SkeletonOf(UIKRigDefinition& Rig)
    {
        const FStructProperty* Property = FindFProperty<FStructProperty>(UIKRigDefinition::StaticClass(), TEXT("Skeleton"));
        check(Property && Property->Struct == FIKRigSkeleton::StaticStruct());
        return *Property->ContainerPtrToValuePtr<FIKRigSkeleton>(&Rig);
    }
}

bool UFFXHumanoidRigLibrary::AddHumanoidChains(UIKRigDefinition* Rig)
{
    const UIKRigController* Controller = UIKRigController::GetController(Rig);
    if (!Controller) return false;

    const FFFXRigChains& Chains = FFXHumanoidRigChains::Get();
    SkeletonOf(*Rig).SetInputSkeleton(NamedBones(Chains), {});
    if (!Controller->SetRetargetRoot(Chains.Pelvis)) return false;
    for (const FFFXRigChain& Chain : Chains.Chains)
    {
        if (Controller->AddRetargetChain(Chain.Name, Chain.Start, Chain.End, NAME_None) != Chain.Name) return false;
    }
    return true;
}
