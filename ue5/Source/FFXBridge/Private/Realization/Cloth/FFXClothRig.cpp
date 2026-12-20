#include "Realization/Cloth/FFXClothRig.h"

#include "Animation/AnimNodeBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Realization/Cloth/FFXClothModel.h"
#include "SceneInterface.h"

namespace
{
    constexpr double GustsPerSecond = 0.5;

    // Bot: Wind sources give their speed in m/s, as Chaos Cloth reads it.
    constexpr double CentimetresPerMetre = 100.0;

    // Bot: How a point has turned from rest, from its neighbours' directions.
    FQuat TurnFromRest(const FFFXClothModel& Cloth, TConstArrayView<FVector> Posed, int32 Index)
    {
        const FFFXClothPoint& Point = Cloth.Points[Index];
        const int32 First = Point.TurnNeighbours[0], Second = Point.TurnNeighbours[1];
        if (First == INDEX_NONE) return FQuat::Identity;

        const FVector RestFirst  = Cloth.Points[First].Rest - Point.Rest;
        const FVector PosedFirst = Posed[First] - Posed[Index];
        if (Second == INDEX_NONE) return FQuat::FindBetweenVectors(RestFirst, PosedFirst);

        const auto Frame = [](const FVector& ToFirst, const FVector& ToSecond)
        {
            return FRotationMatrix::MakeFromXZ(ToFirst, FVector::CrossProduct(ToFirst, ToSecond)).ToQuat();
        };
        return Frame(PosedFirst, Posed[Second] - Posed[Index]) * Frame(RestFirst, Cloth.Points[Second].Rest - Point.Rest).Inverse();
    }
}

FFFXClothRig::FFFXClothRig(TSharedRef<const FFFXClothModel> InModel, const FFFXClothSettings& InSettings)
    : Model(MoveTemp(InModel))
    , Settings(InSettings)
    , Solver(*Model, Settings)
{
}

void FFFXClothRig::PreUpdate(const USkeletalMeshComponent& Component, float DeltaSeconds)
{
    const UWorld& World = *Component.GetWorld();
    ComponentToWorld = Component.GetComponentTransform();
    PendingSeconds  += DeltaSeconds;

    Weather.Gravity = FVector(0.0, 0.0, World.GetGravityZ() * Settings.GravityScale);
    Weather.Wind    = FVector::ZeroVector;
    if (const FSceneInterface* Scene = World.Scene)
    {
        FVector Direction;
        float Speed = 0.0f, MinGust = 0.0f, MaxGust = 0.0f;
        Scene->GetWindParameters_GameThread(ComponentToWorld.GetLocation(), Direction, Speed, MinGust, MaxGust);
        // Bot: Gusts stray from the source's speed by up to its largest gust share.
        const double Gust = MaxGust * FMath::PerlinNoise1D(World.GetTimeSeconds() * GustsPerSecond);
        Weather.Wind = Direction * (Speed * CentimetresPerMetre * (1.0 + Gust));
    }
}

void FFFXClothRig::Evaluate(FPoseContext& Output)
{
    const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
    FCSPose<FCompactPose> Posed;
    Posed.InitPose(Output.Pose);

    const auto BonePose = [&Posed, &Bones](int32 Bone) { return Posed.GetComponentSpaceTransform(Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bone))); };

    TArray<FVector, TInlineAllocator<128>> Targets;
    for (const FFFXClothPoint& Point : Model->Points)
    {
        FVector Target = FVector::ZeroVector;
        for (const FFFXClothPoint::FAnchor& Anchor : Point.Anchors) Target += BonePose(Anchor.Bone).TransformPosition(Anchor.Offset) * Anchor.Weight;
        Targets.Add(ComponentToWorld.TransformPosition(Target));
    }

    Solver.Advance(Targets, ComponentToWorld.GetScale3D().X, PendingSeconds, Weather);

    TArray<FVector, TInlineAllocator<128>> Simulated;
    for (int32 Point = 0; Point < Model->Points.Num(); ++Point) Simulated.Add(ComponentToWorld.InverseTransformPosition(Solver.GetPosition(Point)));

    for (int32 Index = 0; Index < Model->Points.Num(); ++Index)
    {
        const FFFXClothPoint& Point = Model->Points[Index];
        if (Point.IsPinned()) continue;

        const FTransform Pose(TurnFromRest(*Model, Simulated, Index), Simulated[Index]);
        Output.Pose[Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Point.Bone))] = Pose.GetRelativeTransform(BonePose(Point.ParentBone));
    }

    PendingSeconds = 0.0;
}
