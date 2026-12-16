#pragma once

#include "CoreMinimal.h"

// Bot: An FFX bone's parent-local matrix as FFX composes it, for clip channels and CHRDATA rest poses
// alike: S * Rx * Ry * Rz with the translation in row 3 (row-vector), the rotations as FFX's
// FUN_00705ed0 / 5fa0 / 6070 post-multiply them.
namespace FFXBoneLocal
{
    inline FMatrix Compose(const FVector& Radians, const FVector& Translation, const FVector& Scale)
    {
        double SinX, CosX, SinY, CosY, SinZ, CosZ;
        FMath::SinCos(&SinX, &CosX, Radians.X);
        FMath::SinCos(&SinY, &CosY, Radians.Y);
        FMath::SinCos(&SinZ, &CosZ, Radians.Z);

        return FMatrix(
            FPlane(FVector(CosY * CosZ, CosY * SinZ, -SinY) * Scale.X, 0.0),
            FPlane(FVector(SinX * SinY * CosZ - CosX * SinZ, SinX * SinY * SinZ + CosX * CosZ, SinX * CosY) * Scale.Y, 0.0),
            FPlane(FVector(CosX * SinY * CosZ + SinX * SinZ, CosX * SinY * SinZ - SinX * CosZ, CosX * CosY) * Scale.Z, 0.0),
            FPlane(Translation, 1.0));
    }
}
