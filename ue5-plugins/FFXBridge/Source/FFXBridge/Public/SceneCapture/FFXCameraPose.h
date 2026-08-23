#pragma once

#include "CoreMinimal.h"

class FFXStreamCamera;

// Bot: An FFX camera mapped into UE5's world with the same transform as scene geometry.
struct FFXBRIDGE_API FFXCameraPose
{
    FVector   Position         = FVector::ZeroVector;
    FQuat     Rotation         = FQuat::Identity;
    float     FieldOfView      = 0.0f;
    FVector2D ProjectionOffset = FVector2D::ZeroVector;

    static FFXCameraPose From(const FFXStreamCamera& Camera);
};
