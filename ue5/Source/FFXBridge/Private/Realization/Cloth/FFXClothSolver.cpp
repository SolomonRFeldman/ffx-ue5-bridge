#include "Realization/Cloth/FFXClothSolver.h"

#include "Chaos/ImplicitObject.h"
#include "Chaos/PBDEvolution.h"
#include "Chaos/Sphere.h"
#include "Chaos/TriangleMesh.h"
#include "Realization/Cloth/FFXClothModel.h"
#include "Realization/FFXClothSettings.h"

using namespace Chaos::Softs;

namespace
{
    // Bot: FFX solves its cloth once a frame, 30 a second, in one pass over the links. They contradict each other, so solving
    // them further or in shorter steps settles the cloth elsewhere.
    constexpr double FfxFrameSeconds     = 1.0 / 30.0;
    constexpr int32  PassesPerSolve      = 1;
    constexpr double TeleportCentimetres = 300.0;

    // Bot: FFX pushes a patch back along the ground by its part's move in the frame, times the square of that over 1.7 model
    // units. One that moves past a limit it drops straight down instead: 0.3 units on an actor who stands still, 3.4 on one
    // who moves, 17 in battle.
    constexpr double FullTrailCentimetres         = 17.0;
    constexpr double StandingCentimetres          = 1.0;
    constexpr double FarthestStandingCentimetres  = 3.0;
    constexpr double FarthestMovingCentimetres    = 34.0;
    constexpr double FarthestInBattleCentimetres  = 170.0;

    // Bot: Kilograms and centimetres, as Chaos takes them.
    constexpr float SquareCentimetresPerSquareMetre = 1.0e4f;
    constexpr float AirKilogramsPerCubicCentimetre  = 1.225e-6f;

    // Bot: FFX pulls most cloth down this many times as hard as the world does, so air pushes as much harder to lift it.
    constexpr float AirPerFfxGravity                = 3.67f;
    constexpr float LightestPointKilograms          = 1.0e-6f;

    // Bot: FFX lifts a point out of a plane or the ground by this many times its depth.
    constexpr float PlanePush                       = 1.2f;

    // Bot: A sphere flattened or stretched along Z that pushes a point out along the line from its centre, as FFX's
    // ellipsoid does. Not Chaos's scaled sphere: its ISPC collision drops the scaled flag from the type and reads that as
    // a plain sphere.
    class FEllipsoid final : public Chaos::FImplicitObject
    {
    public:
        FEllipsoid(double InRadius, double InHalfLength)
            : FImplicitObject(0, Chaos::ImplicitObjectType::Unknown)
            , Radius(InRadius)
            , HalfLength(InHalfLength)
        {
        }

        virtual Chaos::FReal PhiWithNormal(const Chaos::FVec3& Point, Chaos::FVec3& Normal) const override
        {
            const double FromCentre = Point.Size();
            if (FromCentre < UE_SMALL_NUMBER)
            {
                Normal = Chaos::FVec3(0.0, 0.0, 1.0);
                return -HalfLength;
            }
            Normal = Point / FromCentre;
            const double ToSurface = 1.0 / Chaos::FVec3(Normal.X / Radius, Normal.Y / Radius, Normal.Z / HalfLength).Size();
            return FromCentre - ToSurface;
        }

        virtual uint32 GetTypeHash() const override { return HashCombine(::GetTypeHash(Radius), ::GetTypeHash(HalfLength)); }

    private:
        double Radius;
        double HalfLength;
    };

    // Bot: Everything below its XY plane, pushed out as far as FFX's planes push.
    class FPushingPlane final : public Chaos::FImplicitObject
    {
    public:
        FPushingPlane() : FImplicitObject(0, Chaos::ImplicitObjectType::Unknown) {}

        virtual Chaos::FReal PhiWithNormal(const Chaos::FVec3& Point, Chaos::FVec3& Normal) const override
        {
            Normal = Chaos::FVec3(0.0, 0.0, 1.0);
            return Point.Z * PlanePush;
        }

        virtual uint32 GetTypeHash() const override { return ::GetTypeHash(PlanePush); }
    };

    Chaos::FImplicitObjectPtr ToShape(const FFFXClothCollider& Collider, double Scale)
    {
        const double Radius = Collider.Radius * Scale, HalfLength = Collider.HalfLength * Scale;
        switch (Collider.Shape)
        {
        case FFFXClothCollider::EShape::Plane:
            return MakeImplicitObjectPtr<FPushingPlane>();
        case FFFXClothCollider::EShape::Ellipsoid:
            return MakeImplicitObjectPtr<FEllipsoid>(Radius, HalfLength);
        default:
            return MakeImplicitObjectPtr<Chaos::TSphere<Chaos::FReal, 3>>(Chaos::FVec3(0.0), Radius);
        }
    }
}

FFFXClothSolver::FFFXClothSolver(const FFFXClothModel& InCloth, const FFFXClothSettings& InSettings)
    : Cloth(InCloth)
    , Settings(InSettings)
{
}

FFFXClothSolver::~FFFXClothSolver() = default;

void FFFXClothSolver::Advance(const FFFXClothPose& Pose, int32 FfxFrames, const FFFXClothWeather& Weather)
{
    if (!Evolution) Build(Pose.Scale);
    if (HasTeleported(Pose.Targets))
    {
        RestartAt(Pose);
        return;
    }
    if (FfxFrames <= 0) return;

    MeasureTrail(Pose, FfxFrames);
    CarryAlong(Pose.Frames);

    NextTargets   = Pose.Targets;
    NextColliders = Pose.Colliders;
    FloorHeight   = Pose.FloorHeight;

    // Bot: FFX's gravity and wind grow with the actor, so a model drawn ten times its size still moves as it does at its own.
    for (int32 Group = 0; Group < Cloth.Groups.Num(); ++Group)
    {
        const FVector Push = Weather.Gravity * (Cloth.Groups[Group].GravityScale * Pose.Scale) + TrailAccelerations[Group];
        Evolution->SetGravity(FSolverVec3(Push), Group);
    }

    // Bot: FFX keeps a share of a particle's speed before it adds this frame's pushes.
    for (int32 Frame = 1; Frame <= FfxFrames; ++Frame)
    {
        Remember(Before);
        StepShare = double(Frame) / FfxFrames;
        for (int32 Point = 0; Point < Cloth.Points.Num(); ++Point) Evolution->Particles().V(Point) *= FSolverReal(Cloth.Groups[GroupByPoint[Point]].Retention);
        for (int32 Group = 0; Group < Cloth.Groups.Num(); ++Group) SetAir(Group, FSolverVec3(Weather.Wind * Pose.Scale), Pose.Scale);
        Evolution->AdvanceOneTimeStep(FSolverReal(FfxFrameSeconds));
    }
    Remember(Latest);

    LastTargets = Pose.Targets;
    for (int32 Index = 0; Index < LastCollisions.Num(); ++Index) LastCollisions[Index] = Pose.Colliders[ColliderByCollisionParticle[Index]];
}

void FFFXClothSolver::Hold(const FFFXClothPose& Pose)
{
    if (!Evolution) Build(Pose.Scale);
    RestartAt(Pose);
}

void FFFXClothSolver::MeasureTrail(const FFFXClothPose& Pose, int32 FfxFrames)
{
    const FVector ActorMove = (Pose.ActorLocation - LastActorLocation) / FfxFrames;
    const double ActorRise = Pose.bInBattle ? 0.0 : ActorMove.Z;
    const double Farthest = Pose.bInBattle ? FarthestInBattleCentimetres : ActorMove.Size() > StandingCentimetres ? FarthestMovingCentimetres : FarthestStandingCentimetres;
    const double MostTimes = Pose.bInBattle && Cloth.TrailLimit > 0.0 ? Cloth.TrailLimit : TNumericLimits<double>::Max();
    for (int32 Group = 0; Group < Cloth.Groups.Num(); ++Group)
    {
        const FVector Move = (Pose.Frames[Group].GetLocation() - LastFrames[Group].GetLocation()) / FfxFrames;
        const double AlongGround = FMath::Min(FMath::Square(Move.Size() / FullTrailCentimetres), MostTimes) * Cloth.TrailHorizontal;
        const FVector Trail(Move.X * AlongGround, Move.Y * AlongGround, (Move.Z - ActorRise) * Cloth.TrailVertical);
        TrailAccelerations[Group] = Move.Size() <= Farthest ? -Trail * (Settings.BodyMotion / FMath::Square(FfxFrameSeconds)) : FVector::ZeroVector;
    }
    LastActorLocation = Pose.ActorLocation;
}

// Bot: FFX simulates each patch in its part bone's frame, so the bone's motion takes the patch along and damping works
// only on what it moves against the bone.
void FFFXClothSolver::CarryAlong(TConstArrayView<FTransform> Frames)
{
    TArray<FTransform, TInlineAllocator<32>> Carries;
    for (int32 Group = 0; Group < Cloth.Groups.Num(); ++Group) Carries.Add(LastFrames[Group].Inverse() * Frames[Group]);
    LastFrames = Frames;

    FSolverParticles& Particles = Evolution->Particles();
    for (int32 Group = 0; Group < Cloth.Groups.Num(); ++Group)
    {
        const FTransform& Carry = Carries[Group];
        for (int32 Point = Cloth.Groups[Group].First; Point < Cloth.Groups[Group].First + Cloth.Groups[Group].Count; ++Point)
        {
            Particles.SetX(Point, ToLocal(Carry.TransformPosition(Origin + FVector(Particles.GetX(Point)))));
            Particles.SetP(Point, Particles.GetX(Point));
            Particles.SetV(Point, FSolverVec3(Carry.TransformVectorNoScale(FVector(Particles.GetV(Point)))));
            LastTargets[Point] = Carry.TransformPosition(LastTargets[Point]);
        }
    }

    FSolverCollisionParticles& Colliding = Evolution->CollisionParticles();
    for (int32 Index = 0; Index < GroupByCollisionParticle.Num(); ++Index)
    {
        const FTransform& Carry = Carries[GroupByCollisionParticle[Index]];
        LastCollisions[Index] *= Carry;
        Colliding.SetX(Index, ToLocal(LastCollisions[Index].GetLocation()));
        Colliding.SetR(Index, LastCollisions[Index].GetRotation());
    }
}

void FFFXClothSolver::Remember(TArray<FVector>& InFrames) const
{
    InFrames.SetNumUninitialized(Cloth.Points.Num());
    for (int32 Point = 0; Point < Cloth.Points.Num(); ++Point)
    {
        InFrames[Point] = LastFrames[GroupByPoint[Point]].InverseTransformPosition(Origin + FVector(Evolution->Particles().GetX(Point)));
    }
}

FVector FFFXClothSolver::GetPosition(int32 Point, TConstArrayView<FTransform> Frames, double Share) const
{
    return Frames[GroupByPoint[Point]].TransformPosition(FMath::Lerp(Before[Point], Latest[Point], Share));
}

bool FFFXClothSolver::HasTeleported(TConstArrayView<FVector> Targets) const
{
    if (LastTargets.Num() != Targets.Num()) return true;
    for (int32 Point = 0; Point < Targets.Num(); ++Point)
    {
        if (FVector::DistSquared(Targets[Point], LastTargets[Point]) > FMath::Square(TeleportCentimetres)) return true;
    }
    return false;
}

void FFFXClothSolver::Build(double Scale)
{
    Evolution = MakeUnique<FPBDEvolution>(FSolverParticles(), FSolverCollisionParticles(), TArray<Chaos::TVec3<int32>>(), PassesPerSolve);
    Evolution->SetKinematicUpdateFunction([this](FSolverParticles& Particles, const FSolverReal Seconds, const FSolverReal, const int32 Point)
    {
        Particles.P(Point) = ToLocal(FMath::Lerp(LastTargets[Point], NextTargets[Point], StepShare));
        Particles.V(Point) = (Particles.P(Point) - Particles.X(Point)) / Seconds;
    });

    Evolution->SetCollisionKinematicUpdateFunction([this](FSolverCollisionParticles& Particles, const FSolverReal Seconds, const FSolverReal, const int32 Index)
    {
        const int32 Collider = ColliderByCollisionParticle[Index];
        FTransform Pose;
        Pose.Blend(LastCollisions[Index], NextColliders[Collider], StepShare);
        const FSolverVec3 Was = Particles.GetX(Index);
        Particles.SetX(Index, ToLocal(Pose.GetLocation()));
        Particles.SetR(Index, Pose.GetRotation());
        Particles.V(Index) = (Particles.GetX(Index) - Was) / Seconds;
    });

    AddParticles(Scale);
    AddConstraints(Scale);
    AddCollisions(Scale);
    AddPostCollisions();
    AddAir();
}

// Bot: Constraints take their rest lengths from the particles, so these start in the model's rest shape.
void FFFXClothSolver::AddParticles(double Scale)
{
    for (int32 Group = 0; Group < Cloth.Groups.Num(); ++Group)
    {
        Evolution->AddParticleRange(Cloth.Groups[Group].Count, Group, true);
        for (int32 Point = 0; Point < Cloth.Groups[Group].Count; ++Point) GroupByPoint.Add(Group);
        // Bot: Advance damps as FFX does instead.
        Evolution->SetDamping(0.0f, Group);
    }

    FSolverParticles& Particles = Evolution->Particles();
    for (int32 Point = 0; Point < Cloth.Points.Num(); ++Point)
    {
        const float Mass = FMath::Max(float(Cloth.Points[Point].Area * Scale * Scale) * Settings.Density / SquareCentimetresPerSquareMetre, LightestPointKilograms);
        Particles.SetX(Point, FSolverVec3(Cloth.Points[Point].Rest * Scale));
        Particles.SetP(Point, Particles.GetX(Point));
        Particles.SetV(Point, FSolverVec3(0.0f));
        Particles.M(Point)    = Cloth.Points[Point].IsPinned() ? 0.0f : Mass;
        Particles.InvM(Point) = Cloth.Points[Point].IsPinned() ? 0.0f : 1.0f / Mass;
        Particles.PAndInvM(Point).InvM = Particles.InvM(Point);
    }
}

void FFFXClothSolver::AddConstraints(double Scale)
{
    for (const FFFXClothLink& Link : Cloth.Links) LinkLengths.Add(float(Link.Length * Scale));

    Evolution->AddConstraintRuleRange(1, true);
    Evolution->ConstraintRules()[0] = [this](FSolverParticles& Solved, const FSolverReal)
    {
        ApplyLinks(Solved);
        for (int32 Index = 0; Index < SkippingPoints.Num(); ++Index) PositionsBeforeCollisions[Index] = Solved.GetP(SkippingPoints[Index]);
    };
}

// Bot: FFX's odd links move only B, which nothing pushes back on.
void FFFXClothSolver::ApplyLinks(FSolverParticles& Solved) const
{
    using ERule = FFFXClothLink::ERule;
    for (int32 Index = 0; Index < Cloth.Links.Num(); ++Index)
    {
        const FFFXClothLink& Link = Cloth.Links[Index];
        const bool bPullsB = Link.bPullsB && Solved.InvM(Link.A) > 0.0f && Solved.InvM(Link.B) > 0.0f;
        const FSolverReal ShareA = bPullsB ? 0.0f : Solved.InvM(Link.A), ShareB = Solved.InvM(Link.B);
        if (ShareA + ShareB <= 0.0f) continue;

        const FSolverVec3 Apart = Solved.P(Link.B) - Solved.P(Link.A);
        const FSolverReal Length = Apart.Size();
        if (Length <= UE_SMALL_NUMBER) continue;
        if (Link.Rule == ERule::AtMost  && Length <= LinkLengths[Index]) continue;
        if (Link.Rule == ERule::AtLeast && Length >= LinkLengths[Index]) continue;

        const FSolverVec3 Correction = Apart * ((Length - LinkLengths[Index]) / (Length * (ShareA + ShareB)));
        Solved.P(Link.A) += Correction * ShareA;
        Solved.P(Link.B) -= Correction * ShareB;
    }
}

// Bot: One collision particle per collider a group names, so each group meets only its own.
void FFFXClothSolver::AddCollisions(double Scale)
{
    for (int32 Group = 0; Group < Cloth.Groups.Num(); ++Group)
    {
        const TArray<int32>& Colliders = Cloth.Groups[Group].Colliders;
        if (Colliders.IsEmpty()) continue;

        const int32 First = Evolution->AddCollisionParticleRange(Colliders.Num(), Group, true);
        FSolverCollisionParticles& Particles = Evolution->CollisionParticles();
        for (int32 Index = 0; Index < Colliders.Num(); ++Index)
        {
            Particles.SetGeometry(First + Index, ToShape(Cloth.Colliders[Colliders[Index]], Scale * Cloth.Groups[Group].ColliderScale));
            Particles.SetX(First + Index, FSolverVec3(0.0f));
            Particles.SetR(First + Index, FSolverRotation3::Identity);
            ColliderByCollisionParticle.Add(Colliders[Index]);
            GroupByCollisionParticle.Add(Group);
        }
    }
}

// Bot: Chaos collides whole groups, so the points that skip colliders are put back after each pass of collisions, to
// where the links' rule left them. That rule notes it itself, as Chaos runs separate rules at the same time.
void FFFXClothSolver::AddPostCollisions()
{
    for (int32 Point = 0; Point < Cloth.Points.Num(); ++Point)
    {
        if (Cloth.Points[Point].bSkipsColliders) SkippingPoints.Add(Point);
    }
    PositionsBeforeCollisions.SetNumZeroed(SkippingPoints.Num());
    Evolution->AddPostCollisionConstraintRuleRange(1, true);
    Evolution->PostCollisionConstraintRules()[0] = [this](FSolverParticles& Solved, const FSolverReal)
    {
        for (int32 Index = 0; Index < SkippingPoints.Num(); ++Index) Solved.SetP(SkippingPoints[Index], PositionsBeforeCollisions[Index]);
        if (FloorHeight) RestOnFloor(Solved);
    };
}

void FFFXClothSolver::RestOnFloor(FSolverParticles& Solved) const
{
    const FSolverReal Floor = FSolverReal(*FloorHeight - Origin.Z);
    for (int32 Point = 0; Point < Cloth.Points.Num(); ++Point)
    {
        const FSolverReal Depth = Floor - Solved.P(Point).Z;
        if (Depth > 0.0f && Solved.InvM(Point) > 0.0f) Solved.P(Point).Z += Depth * PlanePush;
    }
}

void FFFXClothSolver::AddAir()
{
    const TConstArrayView<Chaos::FRealSingle> Unweighted;
    for (int32 Group = 0; Group < Cloth.Groups.Num(); ++Group)
    {
        const FFFXClothGroup& Flying = Cloth.Groups[Group];
        TArray<Chaos::TVec3<int32>> Elements;
        for (const FIntVector& Triangle : Flying.Triangles) Elements.Add(Chaos::TVec3<int32>(Triangle.X, Triangle.Y, Triangle.Z));
        if (Elements.IsEmpty()) continue;

        const Chaos::FTriangleMesh& Triangles = *GroupTriangles.Add_GetRef(MakeUnique<Chaos::FTriangleMesh>(MoveTemp(Elements), Flying.First, Flying.First + Flying.Count - 1));
        Evolution->GetVelocityAndPressureField(Group).SetGeometry(&Triangles, Unweighted, Unweighted, Unweighted, Unweighted, Unweighted);
    }
}

void FFFXClothSolver::SetAir(int32 Group, const FSolverVec3& Wind, double Scale)
{
    const FSolverReal Density = FSolverReal(AirKilogramsPerCubicCentimetre * AirPerFfxGravity / Scale);
    const FSolverVec2 Drag(Settings.Drag, Settings.Drag), Lift(Settings.Lift, Settings.Lift);
    FVelocityAndPressureField& Air = Evolution->GetVelocityAndPressureField(Group);
    Air.SetProperties(Drag, Drag, Lift, Lift, Density * StableAirShare(Cloth.Groups[Group], Wind, Density));
    Air.SetVelocity(Wind);
}

// Bot: Chaos's air pushes with the square of the speed it finds at a step's start, so past some speed it throws light cloth
// back faster than it came, and faster again each step. This share of the air stops every point at most.
FSolverReal FFFXClothSolver::StableAirShare(const FFFXClothGroup& Group, const FSolverVec3& Wind, FSolverReal Density) const
{
    const FSolverParticles& Particles = Evolution->Particles();
    const FSolverReal HardestCoefficient = FMath::Max(Settings.Drag, 2.0f * Settings.Lift - Settings.Drag);

    TArray<FSolverReal, TInlineAllocator<64>> Forces, Speeds;
    Forces.SetNumZeroed(Group.Count);
    Speeds.SetNumZeroed(Group.Count);
    for (const FIntVector& Triangle : Group.Triangles)
    {
        const FSolverVec3 A = Particles.GetX(Triangle.X);
        const FSolverReal Area  = 0.5f * FSolverVec3::CrossProduct(Particles.GetX(Triangle.Y) - A, Particles.GetX(Triangle.Z) - A).Size();
        const FSolverReal Speed = (Wind - (Particles.GetV(Triangle.X) + Particles.GetV(Triangle.Y) + Particles.GetV(Triangle.Z)) / 3.0f).Size();
        const FSolverReal Force = 0.5f * Density * Area * HardestCoefficient * Speed * Speed;
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            const int32 Point = Triangle[Corner] - Group.First;
            Forces[Point] += Force;
            Speeds[Point] = FMath::Max(Speeds[Point], Speed);
        }
    }

    FSolverReal Share = 1.0f;
    for (int32 Point = 0; Point < Group.Count; ++Point)
    {
        const FSolverReal SpeedChange = Forces[Point] * Particles.InvM(Group.First + Point) * FSolverReal(FfxFrameSeconds);
        if (SpeedChange > Speeds[Point]) Share = FMath::Min(Share, Speeds[Point] / SpeedChange);
    }
    return Share;
}

void FFFXClothSolver::RestartAt(const FFFXClothPose& Pose)
{
    Origin      = Pose.Targets[0];
    LastTargets = Pose.Targets;
    LastFrames  = Pose.Frames;
    LastCollisions.Reset();

    TrailAccelerations.Init(FVector::ZeroVector, Pose.Frames.Num());
    LastActorLocation = Pose.ActorLocation;

    FSolverParticles& Particles = Evolution->Particles();
    for (int32 Point = 0; Point < Pose.Targets.Num(); ++Point)
    {
        Particles.SetX(Point, ToLocal(Pose.Targets[Point]));
        Particles.SetP(Point, Particles.GetX(Point));
        Particles.SetV(Point, FSolverVec3(0.0f));
    }
    Remember(Latest);
    Before = Latest;

    FSolverCollisionParticles& Colliding = Evolution->CollisionParticles();
    for (int32 Index = 0; Index < ColliderByCollisionParticle.Num(); ++Index)
    {
        const FTransform& Collider = LastCollisions.Add_GetRef(Pose.Colliders[ColliderByCollisionParticle[Index]]);
        Colliding.SetX(Index, ToLocal(Collider.GetLocation()));
        Colliding.SetR(Index, Collider.GetRotation());
    }
}
