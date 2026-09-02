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

        const FMatrix RotationX(FPlane(1, 0, 0, 0), FPlane(0, CosX, SinX, 0), FPlane(0, -SinX, CosX, 0), FPlane(0, 0, 0, 1));
        const FMatrix RotationY(FPlane(CosY, 0, -SinY, 0), FPlane(0, 1, 0, 0), FPlane(SinY, 0, CosY, 0), FPlane(0, 0, 0, 1));
        const FMatrix RotationZ(FPlane(CosZ, SinZ, 0, 0), FPlane(-SinZ, CosZ, 0, 0), FPlane(0, 0, 1, 0), FPlane(0, 0, 0, 1));
        const FMatrix ScaleMatrix(FPlane(Scale.X, 0, 0, 0), FPlane(0, Scale.Y, 0, 0), FPlane(0, 0, Scale.Z, 0), FPlane(0, 0, 0, 1));

        FMatrix Local = ScaleMatrix * RotationX * RotationY * RotationZ;
        Local.M[3][0] = Translation.X;
        Local.M[3][1] = Translation.Y;
        Local.M[3][2] = Translation.Z;
        return Local;
    }
}
