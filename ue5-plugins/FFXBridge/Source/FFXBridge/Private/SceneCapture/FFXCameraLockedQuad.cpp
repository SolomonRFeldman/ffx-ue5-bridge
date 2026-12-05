#include "SceneCapture/FFXCameraLockedQuad.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    // Bot: The engine plane is 100x100 units, so a unit of scale is 100cm of quad.
    constexpr float PlaneMeshExtent = 100.0f;

    constexpr float FrustumSlack = 2.0f;

    constexpr float UnboundedExtent = 1.0e7f;
}

void FFXCameraLockedQuad::FaceCamera(UStaticMeshComponent& Quad)
{
    APlayerCameraManager* CameraManager = UGameplayStatics::GetPlayerCameraManager(&Quad, 0);
    if (!CameraManager) return;

    const FVector  CameraLocation = CameraManager->GetCameraLocation();
    const FRotator CameraRotation = CameraManager->GetCameraRotation();
    const float    HorizontalFov  = CameraManager->GetFOVAngle();

    const float Distance   = GNearClippingPlane * 1.05f;
    const float HalfExtent = Distance * FMath::Tan(FMath::DegreesToRadians(HorizontalFov * 0.5f)) * FrustumSlack;

    const FVector Forward = CameraRotation.Vector();

    Quad.SetWorldLocationAndRotation(
        CameraLocation + Forward * Distance,
        FRotationMatrix::MakeFromZ(-Forward).Rotator());

    const float Scale = (HalfExtent * 2.0f) / PlaneMeshExtent;
    Quad.SetWorldScale3D(FVector(Scale, Scale, 1.0f));
}

FBoxSphereBounds FFXCameraLockedQuad::UnboundedBounds(const FTransform& LocalToWorld)
{
    return FBoxSphereBounds(LocalToWorld.GetLocation(), FVector(UnboundedExtent), UnboundedExtent);
}
