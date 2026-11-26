#include "Realization/Cloth/FFXClothSolver.h"

#include "Chaos/PBDEvolution.h"
#include "Chaos/PBDLongRangeConstraints.h"
#include "Chaos/PBDSpringConstraints.h"
#include "Chaos/TriangleMesh.h"
#include "Realization/Cloth/FFXClothModel.h"
#include "Realization/FFXClothSettings.h"

using namespace Chaos::Softs;

namespace
{
    constexpr double StepSeconds         = 1.0 / 240.0;
    constexpr double LongestFrame        = 0.1;
    constexpr int32  IterationsPerStep   = 16;
    constexpr double TeleportCentimetres = 300.0;

    // Bot: Kilograms and centimetres, as Chaos takes them.
    constexpr float ClothKilogramsPerSquareCentimetre = 0.35e-4f;
    constexpr float AirKilogramsPerCubicCentimetre    = 1.225e-6f;
    constexpr float LightestPointKilograms            = 1.0e-5f;
}

FFFXClothSolver::FFFXClothSolver(const FFFXClothModel& InCloth, const FFFXClothSettings& InSettings)
    : Cloth(InCloth)
    , Settings(InSettings)
{
}

FFFXClothSolver::~FFFXClothSolver() = default;

void FFFXClothSolver::Advance(TConstArrayView<FVector> Targets, double Scale, double DeltaSeconds, const FFFXClothWeather& Weather)
{
    if (!Evolution) Build(Scale);
    if (HasTeleported(Targets))
    {
        RestartAt(Targets);
        return;
    }

    const double Frame = FMath::Min(DeltaSeconds, LongestFrame);
    if (Frame <= 0.0) return;

    Evolution->SetGravity(FSolverVec3(Weather.Gravity));
    Evolution->GetVelocityAndPressureField().SetVelocity(FSolverVec3(Weather.Wind));

    NextTargets = Targets;
    const int32 Steps = FMath::Max(1, FMath::RoundToInt32(Frame / StepSeconds));
    for (int32 Step = 0; Step < Steps; ++Step)
    {
        StepShare = double(Step + 1) / Steps;
        Evolution->AdvanceOneTimeStep(FSolverReal(Frame / Steps));
    }
    LastTargets = Targets;
}

FVector FFFXClothSolver::GetPosition(int32 Point) const
{
    return Origin + FVector(Evolution->Particles().GetX(Point));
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
    Evolution = MakeUnique<FPBDEvolution>(FSolverParticles(), FSolverCollisionParticles(), TArray<Chaos::TVec3<int32>>(), IterationsPerStep);
    Evolution->SetDamping(Settings.Damping);
    Evolution->SetKinematicUpdateFunction([this](FSolverParticles& Particles, const FSolverReal Seconds, const FSolverReal, const int32 Point)
    {
        Particles.P(Point) = ToLocal(FMath::Lerp(LastTargets[Point], NextTargets[Point], StepShare));
        Particles.V(Point) = (Particles.P(Point) - Particles.X(Point)) / Seconds;
    });

    AddParticles(Scale);
    AddConstraints(Scale);
    AddAir();
}

// Bot: Constraints take their rest lengths from the particles, so these start in the model's rest shape.
void FFFXClothSolver::AddParticles(double Scale)
{
    Evolution->AddParticleRange(Cloth.Points.Num(), 0, true);

    FSolverParticles& Particles = Evolution->Particles();
    for (int32 Point = 0; Point < Cloth.Points.Num(); ++Point)
    {
        const float Mass = FMath::Max(float(Cloth.Points[Point].Area * Scale * Scale) * ClothKilogramsPerSquareCentimetre, LightestPointKilograms);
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
    TArray<Chaos::TVec2<int32>> EdgePairs, BendPairs;
    for (const FFFXClothLink& Link : Cloth.Links) (Link.bBend ? BendPairs : EdgePairs).Add(Chaos::TVec2<int32>(Link.A, Link.B));

    for (const FFFXClothTether& Tether : Cloth.Tethers) TetherStorage.Emplace(Tether.Pin, Tether.Point, float(Tether.Length * Scale));
    TetherBatches.Add(TetherStorage);

    const int32 Count = Cloth.Points.Num();
    const FSolverParticles& Particles = Evolution->Particles();
    const TConstArrayView<Chaos::FRealSingle> Unweighted;
    Edges   = MakeUnique<FPBDSpringConstraints>(Particles, 0, Count, EdgePairs, Unweighted, FSolverVec2(1.0f, 1.0f));
    Bends   = MakeUnique<FPBDSpringConstraints>(Particles, 0, Count, BendPairs, Unweighted, FSolverVec2(Settings.BendStiffness, Settings.BendStiffness));
    Tethers = MakeUnique<FPBDLongRangeConstraints>(Particles, 0, Count, TetherBatches, Unweighted, Unweighted);

    Evolution->AddConstraintInitRange(1, true);
    Evolution->ConstraintInits()[0] = [this](FSolverParticles&, const FSolverReal Seconds)
    {
        Edges->ApplyProperties(Seconds, IterationsPerStep);
        Bends->ApplyProperties(Seconds, IterationsPerStep);
        Tethers->ApplyProperties(Seconds, IterationsPerStep);
    };

    Evolution->AddConstraintRuleRange(1, true);
    Evolution->ConstraintRules()[0] = [this](FSolverParticles& Solved, const FSolverReal Seconds)
    {
        Bends->Apply(Solved, Seconds);
        Edges->Apply(Solved, Seconds);
        Tethers->Apply(Solved, Seconds);
    };
}

void FFFXClothSolver::AddAir()
{
    TArray<Chaos::TVec3<int32>> Elements;
    for (const FIntVector& Triangle : Cloth.Triangles) Elements.Add(Chaos::TVec3<int32>(Triangle.X, Triangle.Y, Triangle.Z));
    Triangles = MakeUnique<Chaos::FTriangleMesh>(MoveTemp(Elements), 0, Cloth.Points.Num() - 1);

    const TConstArrayView<Chaos::FRealSingle> Unweighted;
    const FSolverVec2 Drag(Settings.Drag, Settings.Drag), Lift(Settings.Lift, Settings.Lift);
    FVelocityAndPressureField& Air = Evolution->GetVelocityAndPressureField();
    Air.SetGeometry(Triangles.Get(), Unweighted, Unweighted, Unweighted, Unweighted, Unweighted);
    Air.SetProperties(Drag, Drag, Lift, Lift, AirKilogramsPerCubicCentimetre);
}

void FFFXClothSolver::RestartAt(TConstArrayView<FVector> Targets)
{
    Origin      = Targets[0];
    LastTargets = Targets;

    FSolverParticles& Particles = Evolution->Particles();
    for (int32 Point = 0; Point < Targets.Num(); ++Point)
    {
        Particles.SetX(Point, ToLocal(Targets[Point]));
        Particles.SetP(Point, Particles.GetX(Point));
        Particles.SetV(Point, FSolverVec3(0.0f));
    }
}
