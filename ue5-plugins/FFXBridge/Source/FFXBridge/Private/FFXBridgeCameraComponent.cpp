#include "FFXBridgeCameraComponent.h"

void UFFXBridgeCameraComponent::GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView)
{
    Super::GetCameraView(DeltaTime, DesiredView);

    DesiredView.OffCenterProjectionOffset = ProjectionOffset;
}
