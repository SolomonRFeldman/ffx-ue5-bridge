#include "SceneCapture/FFXStreamCamera.h"

#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    // Bot: FFX stores its matrices so that clip_i = dot(position, row_i) - column-vector convention,
    // as its effect vertex shaders apply them. UE applies matrices as row-vector (v * M).
    FMatrix Transposed(const float* CameraBlock, int32 Base)
    {
        FMatrix Out;
        for (int32 Row = 0; Row < 4; ++Row)
        {
            for (int32 Column = 0; Column < 4; ++Column)
            {
                Out.M[Row][Column] = CameraBlock[Base + Column * 4 + Row];
            }
        }
        return Out;
    }
}

void FFXStreamCamera::Read(const float* CameraBlock)
{
    ViewUp        = FVector( CameraBlock[20],  CameraBlock[21],  CameraBlock[22]);
    ViewForward   = FVector(-CameraBlock[24], -CameraBlock[25], -CameraBlock[26]);
    EyePosition   = FVector( CameraBlock[12],  CameraBlock[13],  CameraBlock[14]);
    ProjectionM00 = CameraBlock[32];

    const FMatrix Projection     = Transposed(CameraBlock, 32);
    const FMatrix ViewProjection = Transposed(CameraBlock, 16) * Projection;

    bHasInverseViewProjection = FMath::Abs(ViewProjection.Determinant()) > UE_SMALL_NUMBER;
    if (bHasInverseViewProjection)
    {
        InverseViewProjection = ViewProjection.Inverse();
    }

    // Bot: Two sign flips that cancel: FFX's M[2][3] is -1 where UE's is +1, and UE builds its
    // frustum from Left = -1 + Offset, whose matrix element is the negated offset.
    ProjectionOffset = FVector2D(Projection.M[2][0], Projection.M[2][1]);

    // Bot: clip.z = z*M[2][2] + M[3][2] over clip.w = -z gives (a, b) = (-M[3][2], -M[2][2]).
    DepthMapping = FVector2f(
        static_cast<float>(-Projection.M[3][2]), static_cast<float>(-Projection.M[2][2]));

    ReadDepthUnitScale(Projection);

    ++Revision;
}

// Bot: Row-vector perspective, so near = -M[3][2]/M[2][2]. Measured: 1.0 FFX unit, far/near = 65536.
void FFXStreamCamera::ReadDepthUnitScale(const FMatrix& Projection)
{
    DepthUnitScale = 0.0f;

    const double M22 = Projection.M[2][2];
    if (FMath::Abs(M22) <= UE_SMALL_NUMBER) return;

    const double Near = -Projection.M[3][2] / M22;
    if (!FMath::IsFinite(Near) || Near <= UE_SMALL_NUMBER) return;

    DepthUnitScale =
        static_cast<float>(1.0 / (Near * FMath::Abs(FFXWorldTransform::PositionScale)));
}
