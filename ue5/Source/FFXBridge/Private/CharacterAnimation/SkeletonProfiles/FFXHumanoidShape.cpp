#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidShape.h"

#include "Algo/StableSort.h"

namespace
{
    constexpr double CoincidentDistance = 1e-3;

    // Bot: RestFields hold rotation in centidegrees; FFX stores a quarter turn as 8991..9011.
    bool RestSwapsAxes(const FFFXSkeletonJoint& Joint)
    {
        constexpr int32 QuarterTurn = 9000, Slack = 100;
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            const int32 Angle = FMath::Abs(static_cast<int32>(Joint.RestFields[Axis]));
            const int32 Turns = (Angle + QuarterTurn / 2) / QuarterTurn;
            if (Turns == 0 || FMath::Abs(Angle - Turns * QuarterTurn) > Slack) return false;
        }
        return true;
    }
}

FFFXHumanoidShape::FFFXHumanoidShape(const TArray<FFFXSkeletonJoint>& Joints)
{
    const TArray<FMatrix> World = FFFXSkeletonFile::BindWorldPoses(Joints);
    const int32 Count = Joints.Num();

    Children.SetNum(Count);
    for (int32 Joint = 0; Joint < Count; ++Joint)
    {
        Parents.Add(Joints[Joint].ParentIndex);
        InBody.Add(Joints[Joint].bInSkinnedMesh);
        Weighted.Add(Joints[Joint].bWeighted && InBody[Joint]);
        AxisSwaps.Add(RestSwapsAxes(Joints[Joint]));
        Positions.Add(World[Joint].GetOrigin());
        Depths.Add(Parents[Joint] != INDEX_NONE ? Depths[Parents[Joint]] + 1 : 0);
        if (Parents[Joint] != INDEX_NONE && InBody[Joint]) Children[Parents[Joint]].Add(Joint);

        Weights.Add(Weighted[Joint] ? 1 : 0);
        Reaches.Add(Positions[Joint].Y);
    }

    // Bot: Parents precede children in an FXSK, so one reverse pass accumulates subtrees.
    for (int32 Joint = Count - 1; Joint >= 0; --Joint)
    {
        const int32 Parent = Parents[Joint];
        if (Parent == INDEX_NONE || !InBody[Joint]) continue;

        Weights[Parent] += Weights[Joint];
        Reaches[Parent]  = FMath::Min(Reaches[Parent], Reaches[Joint]);
    }
}

TArray<int32> FFFXHumanoidShape::Limbs(const TArray<int32>& Branches) const
{
    return Branches.FilterByPredicate([this](int32 Joint) { return IsLimb(Joint); });
}

TArray<int32> FFFXHumanoidShape::WeightedInSubtree(int32 Root) const
{
    TArray<int32> Out, Stack = { Root };
    while (!Stack.IsEmpty())
    {
        const int32 Joint = Stack.Pop();
        if (Weighted[Joint]) Out.Add(Joint);
        Stack.Append(Children[Joint]);
    }
    Out.Sort([this](int32 A, int32 B) { return Depths[A] < Depths[B]; });
    return Out;
}

bool FFFXHumanoidShape::IsAncestor(int32 Ancestor, int32 Joint) const
{
    for (int32 Walked = Joint; Walked != INDEX_NONE; Walked = Parents[Walked])
    {
        if (Walked == Ancestor) return true;
    }
    return false;
}

int32 FFFXHumanoidShape::CommonAncestor(int32 A, int32 B) const
{
    for (int32 Walked = B; Walked != INDEX_NONE; Walked = Parents[Walked])
    {
        if (IsAncestor(Walked, A)) return Walked;
    }
    return INDEX_NONE;
}

FFFXHumanoidShape::FWalk FFFXHumanoidShape::Walk(int32 Start, TFunctionRef<bool(const TArray<int32>&)> Stops) const
{
    FWalk Out;
    for (int32 Joint = Start;;)
    {
        Out.Path.Add(Joint);

        const TArray<int32> Branches = Children[Joint].FilterByPredicate([this](int32 Child) { return Weights[Child] > 0; });
        const TArray<int32> LimbBranches = Limbs(Branches);

        if (!LimbBranches.IsEmpty() && !Stops(LimbBranches))
        {
            Joint = Heaviest(LimbBranches);
            continue;
        }

        const bool bLoneWeightedLeaf = LimbBranches.IsEmpty() && Children[Joint].Num() == 1
            && Weighted[Children[Joint][0]] && Children[Children[Joint][0]].IsEmpty();
        if (bLoneWeightedLeaf)
        {
            Joint = Children[Joint][0];
            continue;
        }

        Out.Branches = Branches;
        return Out;
    }
}

TArray<int32> FFFXHumanoidShape::JointsAlong(const TArray<int32>& Path) const
{
    TArray<int32> Out;
    for (int32 Joint : Path)
    {
        if (!Out.IsEmpty() && FVector::Dist(Positions[Joint], Positions[Out.Last()]) < CoincidentDistance) Out.Last() = Joint;
        else Out.Add(Joint);
    }
    return Out;
}

TArray<int32> FFFXHumanoidShape::JointsDownFrom(int32 Start) const
{
    TArray<int32> Path = { Start };
    while (Children[Path.Last()].Num() == 1) Path.Add(Children[Path.Last()][0]);
    return JointsAlong(Path);
}

TArray<int32> FFFXHumanoidShape::JointsBeforeSplit(const TArray<int32>& Path) const
{
    TArray<int32> Out = JointsAlong(Path);
    if (!Out.IsEmpty()) Out.Pop();
    return Out;
}

int32 FFFXHumanoidShape::Heaviest(const TArray<int32>& Branches) const
{
    int32 Best = Branches[0];
    for (int32 Joint : Branches) if (Weights[Joint] > Weights[Best]) Best = Joint;
    return Best;
}

TArray<int32> FFFXHumanoidShape::HeaviestFirst(TArray<int32> Branches) const
{
    Algo::StableSort(Branches, [this](int32 A, int32 B) { return Weights[A] > Weights[B]; });
    return Branches;
}

int32 FFFXHumanoidShape::TotalWeighted() const
{
    int32 Total = 0;
    for (bool bWeighted : Weighted) Total += bWeighted ? 1 : 0;
    return Total;
}
