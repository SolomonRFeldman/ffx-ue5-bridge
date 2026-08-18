#pragma once

#include "CoreMinimal.h"

// Bot: The camera that rendered a streamed frame, read out of the 48 floats the mod carries beside
// the geometry: eye at [12..14], view matrix at [16..31], projection at [32..47].
class FFXBRIDGE_API FFXStreamCamera
{
public:
    void Read(const float* CameraBlock);

    FVector GetViewUp() const      { return ViewUp; }
    FVector GetViewForward() const { return ViewForward; }
    FVector GetEyePosition() const { return EyePosition; }
    double  GetProjectionM00() const { return ProjectionM00; }

    // Bot: False when the block was not a camera.
    bool HasInverseViewProjection() const { return bHasInverseViewProjection; }
    const FMatrix& GetInverseViewProjection() const { return InverseViewProjection; }

    // Bot: UE centimetres -> FFX near-plane units; zero when no usable near plane was derived.
    float GetDepthUnitScale() const { return DepthUnitScale; }

    // Bot: FFX's asymmetric frustum, in UE's own sign convention; zero when centred.
    const FVector2D& GetProjectionOffset() const { return ProjectionOffset; }

    // Bot: (a, b) of ndc = b - a/distance for the scene projection.
    const FVector2f& GetDepthMapping() const { return DepthMapping; }

    // Bot: Bumped on every read, so a consumer can tell a new camera from a repeat.
    int64 GetRevision() const { return Revision; }

private:
    void ReadDepthUnitScale(const FMatrix& Projection);

    FVector ViewUp        = FVector::UpVector;
    FVector ViewForward   = FVector::ForwardVector;
    FVector EyePosition   = FVector::ZeroVector;
    double  ProjectionM00 = 0.0;
    FVector2D ProjectionOffset = FVector2D::ZeroVector;
    FVector2f DepthMapping = FVector2f::ZeroVector;

    FMatrix InverseViewProjection = FMatrix::Identity;
    bool    bHasInverseViewProjection = false;

    float DepthUnitScale = 0.0f;

    int64 Revision = 0;
};
