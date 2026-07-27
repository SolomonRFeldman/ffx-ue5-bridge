#include "FFXCoordinateConverter.h"

float FFXCoordinateConverter::GetAxis(const FVector& V, EFFXAxis Axis)
{
    switch (Axis)
    {
        case EFFXAxis::X:    return V.X;
        case EFFXAxis::Y:    return V.Y;
        case EFFXAxis::Z:    return V.Z;
        case EFFXAxis::NegX: return -V.X;
        case EFFXAxis::NegY: return -V.Y;
        case EFFXAxis::NegZ: return -V.Z;
        default: return 0.f;
    }
}

FVector FFXCoordinateConverter::ConvertPosition(const FVector& FfxPos) const
{
    return FVector(
        GetAxis(FfxPos, XAxisSource),
        GetAxis(FfxPos, YAxisSource),
        GetAxis(FfxPos, ZAxisSource)
    ) * PositionScale;
}

FVector FFXCoordinateConverter::ConvertDirection(const FVector& FfxDir) const
{
    return FVector(
        GetAxis(FfxDir, XDirSource),
        GetAxis(FfxDir, YDirSource),
        GetAxis(FfxDir, ZDirSource)
    );
}

FRotator FFXCoordinateConverter::ConvertRotation(const FMatrix& FfxViewMatrix) const
{
    FVector FfxRight(FfxViewMatrix.M[0][0], FfxViewMatrix.M[0][1], FfxViewMatrix.M[0][2]);
    FVector FfxUp(FfxViewMatrix.M[1][0], FfxViewMatrix.M[1][1], FfxViewMatrix.M[1][2]);
    FVector FfxFwd(-FfxViewMatrix.M[2][0], -FfxViewMatrix.M[2][1], -FfxViewMatrix.M[2][2]);

    FVector UE5Right = ConvertDirection(FfxRight);
    FVector UE5Up = ConvertDirection(FfxUp);
    FVector UE5Fwd = ConvertDirection(FfxFwd);

    FMatrix CamWorld = FMatrix::Identity;
    CamWorld.SetAxis(0, -UE5Fwd);
    CamWorld.SetAxis(1, UE5Right);
    CamWorld.SetAxis(2, UE5Up);

    FRotator Rot = FTransform(CamWorld).GetRotation().Rotator();
    if (bInvertPitch) Rot.Pitch = -Rot.Pitch;
    if (bInvertYaw) Rot.Yaw = -Rot.Yaw;
    return Rot;
}
