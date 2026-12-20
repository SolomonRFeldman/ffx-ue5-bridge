#include "CharacterAnimation/SkeletonProfiles/FFXSoftimageChains.h"

#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidShape.h"

namespace
{
    // Bot: FFFXSkeletonJoint::RestFields: rotation xyz, then translation xyz.
    bool IsAtParent(const FFFXSkeletonJoint& Joint) { return Joint.RestFields[3] == 0 && Joint.RestFields[4] == 0 && Joint.RestFields[5] == 0; }
    bool IsAlongParentX(const FFFXSkeletonJoint& Joint) { return Joint.RestFields[4] == 0 && Joint.RestFields[5] == 0; }
    bool IsUnrotated(const FFFXSkeletonJoint& Joint) { return Joint.RestFields[0] == 0 && Joint.RestFields[1] == 0 && Joint.RestFields[2] == 0; }

    // Bot: Cosine of the angle between two directions; -2 where either has no length, so it never wins.
    double Alignment(const FVector& A, const FVector& B)
    {
        const double Lengths = A.Size() * B.Size();
        return Lengths > 0.0 ? (A | B) / Lengths : -2.0;
    }
}

FFFXSoftimageChains::FFFXSoftimageChains(const TArray<FFFXSkeletonJoint>& Joints, const FFFXHumanoidShape& InShape)
    : Shape(InShape)
{
    ClassifyJoints(Joints);
    BuildChains(Joints);
}

// Bot: Roles over the whole CHRDATA tree: a chain's first bone is the last of a run of joints at their
// parents; its parent is the root; a root's parent, when not itself a first bone, is the previous chain's
// effector, as is an unrotated leaf off its parent. Bones run on along their parent's x.
void FFFXSoftimageChains::ClassifyJoints(const TArray<FFFXSkeletonJoint>& Joints)
{
    const int32 Count = Joints.Num();
    TArray<TArray<int32>> AllChildren;
    AllChildren.SetNum(Count);
    for (int32 Joint = 0; Joint < Count; ++Joint)
    {
        if (Joints[Joint].ParentIndex != INDEX_NONE) AllChildren[Joints[Joint].ParentIndex].Add(Joint);
    }

    TArray<bool> First;
    First.Init(false, Count);
    Bone.Init(false, Count);
    Root.Init(false, Count);
    Effector.Init(false, Count);

    for (int32 Joint = 0; Joint < Count; ++Joint)
    {
        First[Joint] = IsAtParent(Joints[Joint]) && !AllChildren[Joint].IsEmpty()
            && !AllChildren[Joint].ContainsByPredicate([&Joints](int32 Child) { return IsAtParent(Joints[Child]); });
    }
    for (int32 Joint = 0; Joint < Count; ++Joint)
    {
        if (First[Joint] && Joints[Joint].ParentIndex != INDEX_NONE) Root[Joints[Joint].ParentIndex] = true;
    }
    for (int32 Joint = 0; Joint < Count; ++Joint)
    {
        const int32 Parent = Joints[Joint].ParentIndex;
        if (Root[Joint] && Parent != INDEX_NONE && !First[Parent]) Effector[Parent] = true;
        if (AllChildren[Joint].IsEmpty() && IsUnrotated(Joints[Joint]) && !IsAtParent(Joints[Joint])) Effector[Joint] = true;
    }
    for (int32 Joint = 0; Joint < Count; ++Joint)
    {
        const int32 Parent = Joints[Joint].ParentIndex;
        Bone[Joint] = First[Joint]
            || (Parent != INDEX_NONE && Bone[Parent] && !Effector[Joint] && !Root[Joint] && IsAlongParentX(Joints[Joint]));
    }
}

void FFFXSoftimageChains::BuildChains(const TArray<FFFXSkeletonJoint>& Joints)
{
    TMap<int32, int32> ChainOfJoint;
    for (int32 ChainRoot = 0; ChainRoot < Joints.Num(); ++ChainRoot)
    {
        if (!Root[ChainRoot] || !Shape.IsInBody(ChainRoot)) continue;

        for (int32 FirstBone : Shape.ChildrenOf(ChainRoot))
        {
            if (!Bone[FirstBone] || !IsAtParent(Joints[FirstBone]) || Shape.Weight(FirstBone) == 0) continue;

            FChain NewChain{ ChainRoot, { FirstBone } };
            for (;;)
            {
                const TArray<int32>& Below = Shape.ChildrenOf(NewChain.Bones.Last());
                const bool bLeadsOn = Below.ContainsByPredicate([this](int32 Child) { return Effector[Child] && !Shape.IsWeighted(Child) && Shape.Weight(Child) > 0; });
                if (bLeadsOn) break;

                const TArray<int32> Next = Below.FilterByPredicate([this, &Joints](int32 Child) { return Bone[Child] && !IsAtParent(Joints[Child]) && Shape.Weight(Child) > 0; });
                if (Next.IsEmpty()) break;
                NewChain.Bones.Add(Straightest(NewChain.Bones, Next));
            }
            if (const int32* Ending = Shape.ChildrenOf(NewChain.Bones.Last()).FindByPredicate([this](int32 Child) { return Effector[Child]; })) NewChain.Effector = *Ending;

            const int32 Index = Chains.Add(MoveTemp(NewChain));
            for (int32 Joint : Chains[Index].Bones) ChainOfJoint.FindOrAdd(Joint, Index);
            if (Chains[Index].Effector != INDEX_NONE) ChainOfJoint.FindOrAdd(Chains[Index].Effector, Index);
        }
    }

    Children.SetNum(Chains.Num());
    for (int32 Index = 0; Index < Chains.Num(); ++Index)
    {
        int32 Joint = Shape.Parent(Chains[Index].Root);
        while (Joint != INDEX_NONE && !ChainOfJoint.Contains(Joint)) Joint = Shape.Parent(Joint);

        if (Joint == INDEX_NONE) TopChains.Add(Index);
        else Children[ChainOfJoint[Joint]].Add(Index);
    }
}

// Bot: The next bone continues the previous bone's direction; twist and filler helpers leave at an angle.
// The first bone has no direction yet, so weight decides.
int32 FFFXSoftimageChains::Straightest(const TArray<int32>& ChainBones, const TArray<int32>& Next) const
{
    int32 Best = Next[0];
    if (ChainBones.Num() < 2)
    {
        for (int32 Joint : Next) if (Shape.Weight(Joint) > Shape.Weight(Best)) Best = Joint;
        return Best;
    }

    const FVector& Last = Shape.Position(ChainBones.Last());
    const FVector Direction = Last - Shape.Position(ChainBones.Last(1));
    for (int32 Joint : Next)
    {
        const double Score = Alignment(Shape.Position(Joint) - Last, Direction);
        const double BestScore = Alignment(Shape.Position(Best) - Last, Direction);
        if (Score > BestScore || (Score == BestScore && Shape.Weight(Joint) > Shape.Weight(Best))) Best = Joint;
    }
    return Best;
}

bool FFFXSoftimageChains::IsTip(int32 Index) const
{
    return Chains[Index].Bones.Num() == 1 && Children[Index].IsEmpty() && Shape.Weight(Chains[Index].Bones[0]) == 1;
}

TArray<int32> FFFXSoftimageChains::Limbs(int32 Index) const
{
    return Children[Index].FilterByPredicate([this](int32 Child) { return Shape.Weight(Chains[Child].Bones[0]) > 0 && !IsTip(Child); });
}

TArray<int32> FFFXSoftimageChains::Tips(int32 Index) const
{
    return Children[Index].FilterByPredicate([this](int32 Child) { return IsTip(Child); });
}

TArray<int32> FFFXSoftimageChains::SubtreeJoints(int32 Index) const
{
    TArray<int32> Joints, Stack = { Index };
    while (!Stack.IsEmpty())
    {
        const int32 Current = Stack.Pop();
        Joints.Append(Chains[Current].Bones);
        Stack.Append(Children[Current]);
    }
    return Joints;
}

double FFFXSoftimageChains::StartX(int32 Index) const
{
    return Shape.Position(Chains[Index].Bones[0]).X;
}

FVector FFFXSoftimageChains::End(int32 Index) const
{
    const FChain& Ended = Chains[Index];
    return Shape.Position(Ended.Effector != INDEX_NONE ? Ended.Effector : Ended.Bones.Last());
}

int32 FFFXSoftimageChains::Continuing(int32 Index) const
{
    const TArray<int32> Next = Limbs(Index);
    if (Next.Num() <= 1) return Next.IsEmpty() ? INDEX_NONE : Next[0];

    const FVector Direction = End(Index) - Shape.Position(Chains[Index].Bones[0]);
    int32 Best = Next[0];
    for (int32 Child : Next)
    {
        const double Score = Alignment(End(Child) - Shape.Position(Chains[Child].Bones[0]), Direction);
        if (Score > Alignment(End(Best) - Shape.Position(Chains[Best].Bones[0]), Direction)) Best = Child;
    }
    return Best;
}
