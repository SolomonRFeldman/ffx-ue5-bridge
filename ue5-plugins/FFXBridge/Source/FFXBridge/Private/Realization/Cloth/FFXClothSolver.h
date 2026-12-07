#pragma once

#include "CoreMinimal.h"
#include "Chaos/PBDSoftsEvolutionFwd.h"

struct FFFXClothModel;
struct FFFXClothSettings;

namespace Chaos
{
    class FTriangleMesh;

    namespace Softs
    {
        class FPBDEvolution;
        class FPBDLongRangeConstraints;
    }
}

// Bot: The air and gravity cloth moves in, world space.
struct FFFXClothWeather
{
    FVector Gravity = FVector::ZeroVector;
    FVector Wind    = FVector::ZeroVector;
};

// Bot: Moves a cloth's free points in world space with Chaos Cloth's solver, fed the points directly rather than a cloth
// asset. Pinned points follow the model.
class FFFXClothSolver
{
public:
    FFFXClothSolver(const FFFXClothModel& InCloth, const FFFXClothSettings& InSettings);
    ~FFFXClothSolver();

    // Bot: Targets are where the rigid model puts every point. A first call or a teleport restarts at rest there.
    void Advance(TConstArrayView<FVector> Targets, double Scale, double DeltaSeconds, const FFFXClothWeather& Weather);

    FVector GetPosition(int32 Point) const;

private:
    bool HasTeleported(TConstArrayView<FVector> Targets) const;
    void Build(double Scale);
    void AddParticles(double Scale);
    void AddConstraints(double Scale);
    void AddAir();
    void CapLinks(Chaos::Softs::FSolverParticles& Solved) const;
    void RestartAt(TConstArrayView<FVector> Targets);
    FVector3f ToLocal(const FVector& World) const { return FVector3f(World - Origin); }

    const FFFXClothModel& Cloth;
    const FFFXClothSettings& Settings;

    // Bot: The solver's positions are single precision, so they are kept relative to where the cloth last restarted.
    FVector Origin = FVector::ZeroVector;
    TArray<FVector> LastTargets;
    TArray<FVector> NextTargets;
    double StepShare = 0.0;

    // Bot: Chaos keeps references into these.
    TArray<TTuple<int32, int32, float>> TetherStorage;
    TArray<TConstArrayView<TTuple<int32, int32, float>>> TetherBatches;
    TUniquePtr<Chaos::FTriangleMesh> Triangles;

    // Bot: Each link's longest length, scaled. Links only pull, never push, so the cloth folds and bunches freely.
    TArray<float> LinkLengths;

    TUniquePtr<Chaos::Softs::FPBDEvolution> Evolution;
    TUniquePtr<Chaos::Softs::FPBDLongRangeConstraints> Tethers;
};
