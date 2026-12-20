#pragma once

#include "CoreMinimal.h"

// Bot: One welded vertex of a cloth, at rest in component space. Anchors place it as the rigid model would; a
// free point is simulated from there and drives its own leaf Bone.
struct FFFXClothPoint
{
    struct FAnchor
    {
        int32   Bone   = INDEX_NONE;
        FVector Offset = FVector::ZeroVector;
        float   Weight = 0.0f;
    };

    FVector Rest = FVector::ZeroVector;

    // Bot: Its equal share of its piece of cloth; springs barely hold a heavy tassel end on light cord.
    double Area = 0.0;

    TArray<FAnchor, TInlineAllocator<4>> Anchors;
    int32 Bone       = INDEX_NONE;
    int32 ParentBone = INDEX_NONE;

    // Bot: The two neighbours whose directions turn the point, or INDEX_NONE.
    int32 TurnNeighbours[2] = { INDEX_NONE, INDEX_NONE };

    bool IsPinned() const { return Bone == INDEX_NONE; }
};

struct FFFXClothLink
{
    int32  A = INDEX_NONE;
    int32  B = INDEX_NONE;
    double Length = 0.0;
    bool   bBend  = false;
};

// Bot: How far a free point can get from its nearest pin, along the cloth.
struct FFFXClothTether
{
    int32  Pin    = INDEX_NONE;
    int32  Point  = INDEX_NONE;
    double Length = 0.0;
};

// Bot: Every cloth piece of a model, solved together, as Chaos pays much of its cost per solver.
struct FFFXClothModel
{
    TArray<FFFXClothPoint>  Points;
    TArray<FFFXClothLink>   Links;
    TArray<FFFXClothTether> Tethers;
    TArray<FIntVector>      Triangles;

    bool IsEmpty() const { return Points.IsEmpty(); }

    void Append(const FFFXClothModel& Piece)
    {
        const int32 Base = Points.Num();
        for (FFFXClothPoint Point : Piece.Points)
        {
            for (int32& Neighbour : Point.TurnNeighbours)
            {
                if (Neighbour != INDEX_NONE) Neighbour += Base;
            }
            Points.Add(MoveTemp(Point));
        }
        for (const FFFXClothLink& Link : Piece.Links) Links.Add({ Link.A + Base, Link.B + Base, Link.Length, Link.bBend });
        for (const FFFXClothTether& Tether : Piece.Tethers) Tethers.Add({ Tether.Pin + Base, Tether.Point + Base, Tether.Length });
        for (const FIntVector& Triangle : Piece.Triangles) Triangles.Add(Triangle + FIntVector(Base));
    }
};
