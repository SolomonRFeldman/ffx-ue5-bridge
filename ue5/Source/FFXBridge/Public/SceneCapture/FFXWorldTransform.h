#pragma once

#include "CoreMinimal.h"

// Bot: The single FFX -> UE5 world map, baked into streamed vertices and applied explicitly to the
// camera. The negative scale is a deliberate mirror; a mirror maps directions and winding too,
// hence DirectionSign (camera) and the non-reversed index emission in BuildSection.
namespace FFXWorldTransform
{
    inline constexpr float PositionScale = -10.0f;

    inline constexpr float DirectionSign = PositionScale < 0.0f ? -1.0f : 1.0f;

    // Bot: FFX is Y-up; roll 90 makes it Z-up.
    inline FQuat Rotation()
    {
        static const FQuat R = FRotator(0.0f, 0.0f, 90.0f).Quaternion();
        return R;
    }

    // Bot: The same map as a row-vector matrix, for composing with FFX's own matrices.
    inline FMatrix PointMatrix()
    {
        return FScaleMatrix(FVector(PositionScale)) * FQuatRotationMatrix(Rotation());
    }

    // Bot: The same map for FFX field space (y down: game logic and the fp system), which is render
    // space with x and y negated, as the mod's RenderSpace.FromField applies.
    inline FMatrix FieldPointMatrix()
    {
        return FScaleMatrix(FVector(-1.0, -1.0, 1.0)) * PointMatrix();
    }
}
