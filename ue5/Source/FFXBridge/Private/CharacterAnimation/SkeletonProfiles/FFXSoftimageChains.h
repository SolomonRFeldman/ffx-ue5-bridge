#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

class FFFXHumanoidShape;

// Bot: FFX rigs are Softimage chains, as CHRDATA's rest fields show: root, first bone on it, bones along the
// parent's x, then an unrotated effector the next root hangs from. A chain here follows weighted bones, the
// straightest where helpers branch, to an unweighted effector that leads on.
class FFFXSoftimageChains
{
public:
    struct FChain
    {
        int32 Root = INDEX_NONE;
        TArray<int32> Bones;
        int32 Effector = INDEX_NONE;
    };

    FFFXSoftimageChains(const TArray<FFFXSkeletonJoint>& Joints, const FFFXHumanoidShape& Shape);

    bool IsBone(int32 Joint) const { return Bone[Joint]; }
    bool IsRoot(int32 Joint) const { return Root[Joint]; }

    int32 Num() const { return Chains.Num(); }
    const FChain& Chain(int32 Index) const { return Chains[Index]; }
    const TArray<int32>& Bones(int32 Index) const { return Chains[Index].Bones; }

    // Bot: The chains hanging from no chain, the ones the body starts from.
    const TArray<int32>& Tops() const { return TopChains; }
    const TArray<int32>& ChildrenOf(int32 Index) const { return Children[Index]; }

    // Bot: A one-bone leaf chain carrying no weighted joint but its bone: an NPC's mitten, toe or foot
    // pivot, or the inert tip on its head.
    bool IsTip(int32 Index) const;
    TArray<int32> Limbs(int32 Index) const;
    TArray<int32> Tips(int32 Index) const;
    TArray<int32> SubtreeJoints(int32 Index) const;

    double StartX(int32 Index) const;
    // Bot: Where the chain ends: its effector, or its last bone without one.
    FVector End(int32 Index) const;

    // Bot: The child chain that keeps going the way this one points; props and helpers branch off at an
    // angle. INDEX_NONE when no limb hangs from it.
    int32 Continuing(int32 Index) const;

private:
    void ClassifyJoints(const TArray<FFFXSkeletonJoint>& Joints);
    void BuildChains(const TArray<FFFXSkeletonJoint>& Joints);
    int32 Straightest(const TArray<int32>& Bones, const TArray<int32>& Next) const;

    const FFFXHumanoidShape& Shape;
    TArray<bool> Bone;
    TArray<bool> Root;
    TArray<bool> Effector;
    TArray<FChain> Chains;
    TArray<TArray<int32>> Children;
    TArray<int32> TopChains;
};
