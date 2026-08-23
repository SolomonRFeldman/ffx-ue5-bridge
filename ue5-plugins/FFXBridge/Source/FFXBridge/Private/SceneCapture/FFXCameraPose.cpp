#include "SceneCapture/FFXCameraPose.h"

#include "SceneCapture/FFXStreamCamera.h"
#include "SceneCapture/FFXWorldTransform.h"

FFXCameraPose FFXCameraPose::From(const FFXStreamCamera& Camera)
{
    constexpr float DirectionSign = FFXWorldTransform::DirectionSign;

    const FQuat World = FFXWorldTransform::Rotation();
    const FVector FwdUe = World.RotateVector(Camera.GetViewForward() * DirectionSign);
    const FVector UpUe  = World.RotateVector(Camera.GetViewUp() * DirectionSign);

    FFXCameraPose Pose;
    Pose.Position = World.RotateVector(Camera.GetEyePosition() * FFXWorldTransform::PositionScale);
    Pose.Rotation = FRotationMatrix::MakeFromXZ(FwdUe, UpUe).ToQuat();

    Pose.FieldOfView = Camera.GetProjectionM00() > KINDA_SMALL_NUMBER
        ? static_cast<float>(2.0 * FMath::RadiansToDegrees(FMath::Atan(1.0 / Camera.GetProjectionM00())))
        : 0.0f;

    Pose.ProjectionOffset = Camera.GetProjectionOffset();
    return Pose;
}
