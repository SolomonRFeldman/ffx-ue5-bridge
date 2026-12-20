#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

// Bot: The tree of the joints an FFX model's skinned body carries, with what humanoid labelling reads per
// joint: bind position, how many weighted joints its subtree holds, and the highest point it reaches (FFX
// model space is Y-down, -z forward, +x left). The other CHRDATA bones are left out of the tree.
class FFFXHumanoidShape
{
public:
    // Bot: A run of joints walked from some start, and the weighted branches leaving its end.
    struct FWalk
    {
        TArray<int32> Path;
        TArray<int32> Branches;
    };

    explicit FFFXHumanoidShape(const TArray<FFFXSkeletonJoint>& Joints);

    int32 Num() const { return Parents.Num(); }
    bool IsInBody(int32 Joint) const { return InBody[Joint]; }
    int32 Parent(int32 Joint) const { return Parents[Joint]; }
    int32 Depth(int32 Joint) const { return Depths[Joint]; }
    int32 Weight(int32 Joint) const { return Weights[Joint]; }
    double Reach(int32 Joint) const { return Reaches[Joint]; }
    bool IsWeighted(int32 Joint) const { return Weighted[Joint]; }
    const FVector& Position(int32 Joint) const { return Positions[Joint]; }
    const TArray<int32>& ChildrenOf(int32 Joint) const { return Children[Joint]; }
    // Bot: The joint's rest rotation only swaps axes (every angle a nonzero multiple of a quarter turn): a frame, not a bend.
    bool SwapsAxes(int32 Joint) const { return AxisSwaps[Joint]; }

    bool IsLimb(int32 Joint) const { return !Children[Joint].IsEmpty() && Weights[Joint] >= 2; }
    TArray<int32> Limbs(const TArray<int32>& Branches) const;
    TArray<int32> WeightedInSubtree(int32 Root) const;
    bool IsAncestor(int32 Ancestor, int32 Joint) const;
    int32 CommonAncestor(int32 A, int32 B) const;

    // Bot: Follows the heaviest limb until Stops(limbs) or the chain ends. A lone weighted leaf (a toe
    // tip) is followed; helper leaves are not.
    FWalk Walk(int32 Start, TFunctionRef<bool(const TArray<int32>&)> Stops) const;

    // Bot: One joint per run of coincident joints: the deepest, which carries the run's rotation.
    TArray<int32> JointsAlong(const TArray<int32>& Path) const;
    TArray<int32> JointsBeforeSplit(const TArray<int32>& Path) const;
    // Bot: JointsAlong the run of only children from Start, which ends at a leaf or a split.
    TArray<int32> JointsDownFrom(int32 Start) const;

    int32 Heaviest(const TArray<int32>& Branches) const;
    TArray<int32> HeaviestFirst(TArray<int32> Branches) const;
    int32 TotalWeighted() const;

private:
    TArray<int32>   Parents;
    TArray<int32>   Depths;
    TArray<int32>   Weights;
    TArray<double>  Reaches;
    TArray<bool>    InBody;
    TArray<bool>    Weighted;
    TArray<bool>    AxisSwaps;
    TArray<FVector> Positions;
    TArray<TArray<int32>> Children;
};
