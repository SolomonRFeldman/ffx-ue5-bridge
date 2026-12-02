#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"

#include "FFXBridgeCameraComponent.generated.h"

// Bot: FFX pans partly by shifting the projection centre, which UCameraComponent cannot express -
// the field exists only on FMinimalViewInfo. Dropping it skews the 3D scene against the backdrop. The view keeps FFX's
// aspect, letterboxed in any other viewport as FFX's own window is.
UCLASS()
class FFXBRIDGE_API UFFXBridgeCameraComponent : public UCameraComponent
{
    GENERATED_BODY()

public:
    // Bot: In UE's own sign convention; FFXStreamCamera negates FFX's on the way in.
    void SetProjectionOffset(const FVector2D& InProjectionOffset) { ProjectionOffset = InProjectionOffset; }

    virtual void GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView) override;

private:
    FVector2D ProjectionOffset = FVector2D::ZeroVector;
};
