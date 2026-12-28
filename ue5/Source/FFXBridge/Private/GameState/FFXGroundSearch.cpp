#include "GameState/FFXGroundSearch.h"

#include "GameState/FFXLevelTypes.h"

namespace
{
    // Bot: How far the ground may be above a point meant to be on it, as feet sink into a slope.
    constexpr double StepHeight = 50.0;
}

bool FFXGroundSearch::TryFindBelow(const FFFXLevelGround& Ground, const FVector& Location, FFFXGroundPoint& Out)
{
    const FVector2D Point(Location);
    bool bFound = false;
    for (const FFFXGroundTriangle& Triangle : Ground.Triangles)
    {
        const FVector2D A(Triangle.A), B(Triangle.B), C(Triangle.C);
        const double Area = FVector2D::CrossProduct(B - A, C - A);
        if (FMath::Abs(Area) < UE_KINDA_SMALL_NUMBER) continue;

        const double WeightA = FVector2D::CrossProduct(B - Point, C - Point) / Area;
        const double WeightB = FVector2D::CrossProduct(C - Point, A - Point) / Area;
        const double WeightC = 1.0 - WeightA - WeightB;
        if (WeightA < 0.0 || WeightB < 0.0 || WeightC < 0.0) continue;

        const double Height = WeightA * Triangle.A.Z + WeightB * Triangle.B.Z + WeightC * Triangle.C.Z;
        if (Height > Location.Z + StepHeight || (bFound && Height <= Out.Location.Z)) continue;

        bFound = true;
        Out.Location = FVector(Point, Height);
        Out.Light = static_cast<float>(WeightA * Triangle.LightA + WeightB * Triangle.LightB + WeightC * Triangle.LightC);
        Out.bWalkable = Triangle.bWalkable;
    }
    return bFound;
}
