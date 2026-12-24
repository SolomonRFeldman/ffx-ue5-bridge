#pragma once

#include "CoreMinimal.h"
#include "Chaos/PBDSoftsEvolutionFwd.h"

struct FFFXClothGroup;
struct FFFXClothModel;
struct FFFXClothSettings;

namespace Chaos
{
    class FTriangleMesh;

    namespace Softs
    {
        class FPBDEvolution;
    }
}

// Bot: The air and gravity cloth moves in, world space.
struct FFFXClothWeather
{
    FVector Gravity = FVector::ZeroVector;
    FVector Wind    = FVector::ZeroVector;
};

// Bot: Where the rigid model puts every point, its bones every collider, and each group's frame bone, which carries the
// group along, at the model's scale. FFX measures the frames' moves against ActorLocation, by other rules in battle; a
// FloorHeight is the ground the cloth rests on.
struct FFFXClothPose
{
    TConstArrayView<FVector>    Targets;
    TConstArrayView<FTransform> Colliders;
    TConstArrayView<FTransform> Frames;
    double Scale = 1.0;
    FVector ActorLocation = FVector::ZeroVector;
    bool bInBattle = false;
    TOptional<double> FloorHeight;
};

// Bot: Moves a cloth's free points in world space with Chaos Cloth's solver, fed the points directly rather than a cloth
// asset: one solver group per cloth group, its colliders that group's collision particles. Pinned points follow the model.
// It solves once per frame of FFX's, as FFX's links only settle as FFX's do at that rate.
class FFFXClothSolver
{
public:
    FFFXClothSolver(const FFFXClothModel& InCloth, const FFFXClothSettings& InSettings);
    ~FFFXClothSolver();

    // Bot: Solves the FFX frames that end on the pose. A first call or a teleport restarts at rest on it.
    void Advance(const FFFXClothPose& Pose, int32 FfxFrames, const FFFXClothWeather& Weather);

    // Bot: Puts every point at its target, at rest; Advance goes on from there.
    void Hold(const FFFXClothPose& Pose);

    bool HasStarted() const { return LastTargets.Num() > 0; }

    // Bot: A point on the groups' frames as they are now, Share of the way from the last solve but one to the last.
    FVector GetPosition(int32 Point, TConstArrayView<FTransform> Frames, double Share) const;

private:
    bool HasTeleported(TConstArrayView<FVector> Targets) const;
    void Build(double Scale);
    void AddParticles(double Scale);
    void AddConstraints(double Scale);
    void AddCollisions(double Scale);
    void AddPostCollisions();
    void RestOnFloor(Chaos::Softs::FSolverParticles& Solved) const;
    void AddAir();
    void SetAir(int32 Group, const Chaos::Softs::FSolverVec3& Wind, double Scale);
    Chaos::Softs::FSolverReal StableAirShare(const FFFXClothGroup& Group, const Chaos::Softs::FSolverVec3& Wind, Chaos::Softs::FSolverReal Density) const;
    void ApplyLinks(Chaos::Softs::FSolverParticles& Solved) const;
    void RestartAt(const FFFXClothPose& Pose);
    void CarryAlong(TConstArrayView<FTransform> Frames);
    void MeasureTrail(const FFFXClothPose& Pose, int32 FfxFrames);
    void Remember(TArray<FVector>& InFrames) const;
    FVector3f ToLocal(const FVector& World) const { return FVector3f(World - Origin); }

    const FFFXClothModel& Cloth;
    const FFFXClothSettings& Settings;

    // Bot: The solver's positions are single precision, so they are kept relative to where the cloth last restarted.
    FVector Origin = FVector::ZeroVector;
    TArray<FVector> LastTargets;
    TArray<FVector> NextTargets;
    TArray<FTransform> LastCollisions;
    TArray<FTransform> NextColliders;
    TArray<FTransform> LastFrames;
    double StepShare = 0.0;

    // Bot: Per group, the push back its frame's last move gives it.
    TArray<FVector> TrailAccelerations;
    FVector LastActorLocation = FVector::ZeroVector;

    // Bot: The last two solves, each point in its group's frame.
    TArray<int32> GroupByPoint;
    TArray<FVector> Before;
    TArray<FVector> Latest;

    TOptional<double> FloorHeight;

    // Bot: Per collision particle, the model's collider it is and the group it stops; a collider several groups name is
    // one particle each.
    TArray<int32> ColliderByCollisionParticle;
    TArray<int32> GroupByCollisionParticle;

    // Bot: Chaos keeps references to these.
    TArray<TUniquePtr<Chaos::FTriangleMesh>> GroupTriangles;

    // Bot: The points that skip colliders, and where each was before Chaos's collisions last moved it.
    TArray<int32> SkippingPoints;
    TArray<FVector3f> PositionsBeforeCollisions;

    // Bot: Each link's length, scaled.
    TArray<float> LinkLengths;

    TUniquePtr<Chaos::Softs::FPBDEvolution> Evolution;
};
