#pragma once

#include "CoreMinimal.h"

// Bot: One point of a cloth, at rest in component space. Anchors place it as the rigid model would. A pinned point stays
// there; a free one is simulated from there. A point with a Bone drives it, and the vertices bound to it follow.
struct FFFXClothPoint
{
    struct FAnchor
    {
        int32   Bone   = INDEX_NONE;
        FVector Offset = FVector::ZeroVector;
        float   Weight = 0.0f;
    };

    FVector Rest = FVector::ZeroVector;

    // Bot: Its equal share of its group's cloth; springs barely hold a heavy tassel end on light cord.
    double Area = 0.0;

    TArray<FAnchor, TInlineAllocator<4>> Anchors;
    int32 Bone       = INDEX_NONE;
    int32 ParentBone = INDEX_NONE;
    bool  bPinned    = false;

    // Bot: FFX poses it with the body each frame, so it goes back there while the cloth doesn't run; any other stays put.
    bool  bSkinned   = false;

    // Bot: It passes through its group's colliders, as the last few particles of some of FFX's patches do.
    bool  bSkipsColliders = false;

    // Bot: The parent bone's turn at rest, in component space.
    FQuat ParentRest = FQuat::Identity;

    // Bot: The points it shares a triangle with, whose directions give how it has turned. Links also tie cloth to the body.
    TArray<int32> Neighbours;

    bool IsPinned() const { return bPinned; }
};

// Bot: A distance rule between two points: the cloth may stretch to Length but not past it, may fold to it but not
// closer, or holds it. Both ends give way by their masses, or only B, as in FFX's odd types.
struct FFFXClothLink
{
    enum class ERule : uint8 { AtMost, AtLeast, Exactly };

    int32  A = INDEX_NONE;
    int32  B = INDEX_NONE;
    double Length = 0.0;
    ERule  Rule = ERule::AtMost;
    bool   bPullsB = false;
};

// Bot: A shape on a bone that the cloth of the groups naming it stays out of. Local is its frame in the bone's rest:
// planes face along its Z, ellipsoids reach HalfLength along it and Radius around it.
struct FFFXClothCollider
{
    enum class EShape : uint8 { Sphere, Plane, Ellipsoid };

    EShape     Shape = EShape::Sphere;
    int32      Bone  = INDEX_NONE;
    FTransform Local;
    double     Radius = 0.0;
    double     HalfLength = 0.0;
};

// Bot: One of FFX's cloth patches: a run of points that feels its own share of gravity, keeps its own share of speed each
// of FFX's 30ths of a second, flies on its own Triangles and stays out of its own Colliders, at its own scale of them.
struct FFFXClothGroup
{
    int32  First = 0;
    int32  Count = 0;

    // Bot: The bone whose frame FFX simulates the patch in, so the patch moves with it and only drags against it.
    int32  Frame = INDEX_NONE;
    double GravityScale = 1.0;
    double Retention = 1.0;
    double ColliderScale = 1.0;
    TArray<FIntVector> Triangles;
    TArray<int32> Colliders;
};

// Bot: Every cloth patch of a model, solved together, as Chaos pays much of its cost per solver.
struct FFFXClothModel
{
    TArray<FFFXClothPoint>    Points;
    TArray<FFFXClothLink>     Links;
    TArray<FFFXClothGroup>    Groups;
    TArray<FFFXClothCollider> Colliders;

    // Bot: How hard the cloth is pushed back as its group's frame moves, up and down and along the ground.
    double TrailVertical   = 0.0;
    double TrailHorizontal = 0.0;
    // Bot: The most a frame's move along the ground is multiplied by in battle; 0 for no limit.
    double TrailLimit      = 0.0;

    bool IsEmpty() const { return Points.IsEmpty(); }
};
