#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "SceneCapture/FFXCameraPose.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "FFXCameraSubsystem.generated.h"

// FFX's camera.
UCLASS(MinimalAPI)
class UFFXCameraSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    virtual FString Describe() const override;

    // Where FFX's camera is and looks, along its X axis. While FFX draws no 3D scene, where it last was.
    UFUNCTION(BlueprintPure, Category = "FFX|Camera", meta = (DisplayName = "Get FFX Camera Transform"))
    FFXBRIDGE_API FTransform GetTransform() const;

    // Across the picture's width, in degrees.
    UFUNCTION(BlueprintPure, Category = "FFX|Camera", meta = (DisplayName = "Get FFX Field Of View"))
    FFXBRIDGE_API float GetFieldOfView() const;

    // Bot: The bridge's: it gives the camera of each frame it puts on screen, whose pixels were drawn with it.
    void Follow(const FFXStreamCamera& Shown);
    // Bot: The camera as FFX has it, for what draws FFX's picture. Its depth mapping is zero before FFX has drawn a scene.
    const FFXStreamCamera& GetFrameCamera() const { return Camera; }
    // Bot: The same camera in UE5's world, its off-centre projection too.
    const FFXCameraPose& GetPose() const { return Pose; }

private:
    FFXStreamCamera Camera;
    FFXCameraPose Pose;
};
