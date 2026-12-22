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

    constexpr double FfxFramesPerSecond = 30.0;

    // Bot: The most FFX frames solved at once; a longer gap, as when the cloth wasn't posed, isn't caught up on.
    constexpr int32 MostFramesAtOnce = 3;

    constexpr int32 TurnIterations = 10;

    // Bot: The turn that best takes a point's rest directions to its neighbours onto their posed ones, refined from
    // the last (Mueller et al., "A Robust Method to Extract the Rotational Part of Deformations", 2016), so a folding
    // neighbour never flips it.
    FQuat FitTurn(const FFFXClothModel& Cloth, TConstArrayView<FVector> Posed, int32 Index, const FQuat& Last)
    {
        const FFFXClothPoint& Point = Cloth.Points[Index];
        FVector Spread[3] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
        for (const int32 Neighbour : Point.Neighbours)
        {
            const FVector Rest = Cloth.Points[Neighbour].Rest - Point.Rest;
            const FVector Now  = Posed[Neighbour] - Posed[Index];
            Spread[0] += Now * Rest.X;
            Spread[1] += Now * Rest.Y;
            Spread[2] += Now * Rest.Z;
        }

        FQuat Turn = Last;
        for (int32 Iteration = 0; Iteration < TurnIterations; ++Iteration)
        {
            const FVector Axes[3] = { Turn.GetAxisX(), Turn.GetAxisY(), Turn.GetAxisZ() };
            FVector Spin = FVector::ZeroVector;
            double Agreement = 0.0;
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                Spin      += FVector::CrossProduct(Axes[Axis], Spread[Axis]);
                Agreement += FVector::DotProduct(Axes[Axis], Spread[Axis]);
            }
            Spin /= FMath::Abs(Agreement) + UE_SMALL_NUMBER;

            const double Angle = Spin.Size();
            if (Angle < UE_KINDA_SMALL_NUMBER) break;
            Turn = (FQuat(Spin / Angle, Angle) * Turn).GetNormalized();
        }
        return Turn;
    }
}

FFFXClothRig::FFFXClothRig(TSharedRef<const FFFXClothModel> InModel, const FFFXClothSettings& InSettings)
    : Model(MoveTemp(InModel))
    , Settings(InSettings)
    , Solver(*Model, Settings)
{
}

void FFFXClothRig::SetScene(int64 FfxTick, const FFFXActorCloth& InFfxCloth, bool bInAttached)
{
    SceneTick    = FfxTick;
    NextFfxCloth = InFfxCloth;
    bAttached    = bInAttached;
}

void FFFXClothRig::PreUpdate(const USkeletalMeshComponent& Component, float DeltaSeconds)
{
    const UWorld& World = *Component.GetWorld();
    ComponentToWorld = Component.GetComponentTransform();
    FfxCloth         = NextFfxCloth;
    ActorLocation    = bAttached ? FVector::ZeroVector : ComponentToWorld.GetLocation();

    SecondsSinceTick = SceneTick == Tick ? SecondsSinceTick + DeltaSeconds : 0.0;
    PendingFrames    = int32(FMath::Clamp<int64>(PendingFrames + FMath::Max<int64>(0, SceneTick - Tick), 0, MostFramesAtOnce));
    Tick             = SceneTick;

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

    TArray<FTransform, TInlineAllocator<16>> Colliders;
    for (const FFFXClothCollider& Collider : Model->Colliders)
    {
        FTransform World = Collider.Local * BonePose(Collider.Bone) * ComponentToWorld;
        World.SetScale3D(FVector::OneVector);
        Colliders.Add(World);
    }

    TArray<FTransform, TInlineAllocator<32>> Frames;
    for (const FFFXClothGroup& Group : Model->Groups) Frames.Add(BonePose(Group.Frame) * ComponentToWorld);

    FFFXClothPose Pose = { Targets, Colliders, Frames, ComponentToWorld.GetScale3D().X, ActorLocation, FfxCloth.bInBattle };
    if (FfxCloth.bOnFloor) Pose.FloorHeight = ActorLocation.Z;
    TArray<FVector, TInlineAllocator<128>> Shown;
    if (FfxCloth.bRuns)
    {
        Stopped.Reset();
        Solver.Advance(Pose, PendingFrames, Weather);
        const double Share = FMath::Min(1.0, SecondsSinceTick * FfxFramesPerSecond);
        for (int32 Point = 0; Point < Model->Points.Num(); ++Point) Shown.Add(Model->Points[Point].IsPinned() ? Targets[Point] : Solver.GetPosition(Point, Frames, Share));
    }
    else
    {
        if (Stopped.IsEmpty())
        {
            for (int32 Point = 0; Point < Model->Points.Num(); ++Point)
            {
                const FVector Where = Solver.HasStarted() ? Solver.GetPosition(Point, Frames, 1.0) : Targets[Point];
                Stopped.Add(BonePose(Model->Points[Point].ParentBone).InverseTransformPosition(ComponentToWorld.InverseTransformPosition(Where)));
            }
        }

        for (int32 Point = 0; Point < Model->Points.Num(); ++Point)
        {
            const FFFXClothPoint& Cloth = Model->Points[Point];
            Shown.Add(Cloth.bSkinned ? Targets[Point] : ComponentToWorld.TransformPosition(BonePose(Cloth.ParentBone).TransformPosition(Stopped[Point])));
        }
        Pose.Targets = Shown;
        Solver.Hold(Pose);
    }

    TArray<FVector, TInlineAllocator<128>> Simulated;
    for (const FVector& Point : Shown) Simulated.Add(ComponentToWorld.InverseTransformPosition(Point));

    if (Turns.Num() != Model->Points.Num()) Turns.Init(FQuat::Identity, Model->Points.Num());
    const auto TurnOfParent = [this, &BonePose](int32 Point) { return BonePose(Model->Points[Point].ParentBone).GetRotation() * Model->Points[Point].ParentRest.Inverse(); };
    for (int32 Point = 0; Point < Model->Points.Num(); ++Point)
    {
        const FQuat Parent = TurnOfParent(Point);
        Turns[Point] = Parent.Inverse() * FitTurn(*Model, Simulated, Point, Parent * Turns[Point]);
    }

    for (int32 Index = 0; Index < Model->Points.Num(); ++Index)
    {
        const FFFXClothPoint& Point = Model->Points[Index];
        if (Point.Bone == INDEX_NONE) continue;

        const FTransform Turned(TurnOfParent(Index) * Turns[Index], Simulated[Index]);
        Output.Pose[Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Point.Bone))] = Turned.GetRelativeTransform(BonePose(Point.ParentBone));
    }

    PendingFrames = 0;
}
