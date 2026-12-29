#include "GameState/FFXCameraSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXCameraSubsystem)

void UFFXCameraSubsystem::Follow(const FFXStreamCamera& Shown)
{
    Camera = Shown;
    Pose = FFXCameraPose::From(Shown);
}

FTransform UFFXCameraSubsystem::GetTransform() const { return FTransform(Pose.Rotation, Pose.Position); }
float UFFXCameraSubsystem::GetFieldOfView() const { return Pose.FieldOfView; }

FString UFFXCameraSubsystem::Describe() const
{
    return FString::Printf(TEXT("at %s, field of view %.1f"), *GetTransform().ToHumanReadableString(), GetFieldOfView());
}
