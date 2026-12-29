#pragma once

#include "CoreMinimal.h"
#include "SceneCapture/FFXWorldTransform.h"

// Bot: FFX character model space -> Unreal component space: Unreal (X, Y, Z) = FFX (X, -Z, -Y), x10.
namespace FFXModelBasis
{
    inline constexpr double UnitsToCentimetres = 10.0;

    // Bot: Unreal axis i reads FFX axis AxisSource[i] with sign AxisSign[i].
    inline constexpr int32  AxisSource[3] = { 0, 2, 1 };
    inline constexpr double AxisSign[3]   = { 1.0, -1.0, -1.0 };

    // Bot: Row-vector map of a model-space point to component space, units included.
    inline FMatrix PointMatrix()
    {
        FMatrix Result(EForceInit::ForceInitToZero);
        for (int32 Axis = 0; Axis < 3; ++Axis) Result.M[AxisSource[Axis]][Axis] = AxisSign[Axis] * UnitsToCentimetres;
        Result.M[3][3] = 1.0;
        return Result;
    }

    inline FVector PointToUnreal(const FVector& Ffx)
    {
        return FVector(AxisSign[0] * Ffx[AxisSource[0]], AxisSign[1] * Ffx[AxisSource[1]], AxisSign[2] * Ffx[AxisSource[2]]) * UnitsToCentimetres;
    }

    // Bot: An FFX model-space joint matrix as a component-space transform: basis conjugated by the
    // axis map, translation mapped and scaled.
    inline FTransform ToUnreal(const FMatrix& FfxMatrix)
    {
        FMatrix Result = FMatrix::Identity;

        for (int32 Row = 0; Row < 3; ++Row)
        {
            for (int32 Column = 0; Column < 3; ++Column)
            {
                Result.M[Row][Column] = AxisSign[Row] * AxisSign[Column] * FfxMatrix.M[AxisSource[Row]][AxisSource[Column]];
            }
            Result.M[3][Row] = AxisSign[Row] * FfxMatrix.M[3][AxisSource[Row]] * UnitsToCentimetres;
        }

        return FTransform(Result);
    }

    // Bot: Component-to-world for a root whose space this is, from the matrix FFX draws the model with in its render space:
    // component point -> FFX model point -> FFX render world -> Unreal world.
    inline FTransform ToWorld(const FMatrix& RenderMatrix)
    {
        return FTransform(PointMatrix().Inverse() * RenderMatrix * FFXWorldTransform::PointMatrix());
    }

    // Bot: ToUnreal undone: a component-space transform as an FFX model-space matrix.
    inline FMatrix ToFfx(const FTransform& Unreal)
    {
        static const FMatrix FfxToComponent = PointMatrix(), ComponentToFfx = PointMatrix().Inverse();
        return FfxToComponent * Unreal.ToMatrixWithScale() * ComponentToFfx;
    }

    inline TArray<FTransform> ToUnreal(TConstArrayView<FMatrix> FfxMatrices)
    {
        TArray<FTransform> Result;
        Result.Reserve(FfxMatrices.Num());
        for (const FMatrix& Matrix : FfxMatrices) Result.Add(ToUnreal(Matrix));
        return Result;
    }
}
