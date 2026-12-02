#include "FFXBridgeCameraComponent.h"

#include "Display/FFXScreenAspect.h"

void UFFXBridgeCameraComponent::GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView)
{
    Super::GetCameraView(DeltaTime, DesiredView);

    DesiredView.OffCenterProjectionOffset = ProjectionOffset;
    DesiredView.bConstrainAspectRatio = true;
    DesiredView.AspectRatio = FFXScreenAspect::Ratio;
}
