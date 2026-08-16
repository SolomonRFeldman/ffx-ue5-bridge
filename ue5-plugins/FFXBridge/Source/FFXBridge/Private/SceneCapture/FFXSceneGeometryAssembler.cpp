#include "SceneCapture/FFXSceneGeometryAssembler.h"

#include "Algo/Sort.h"
#include "SceneCapture/FFXWorldTransform.h"

int32 FFXSceneGeometryAssembler::Fill(
    const FFXSceneGeometryStream::FFrame& Frame, int64 GroupKey,
    TArrayView<const int32> DrawIndices, bool bSortBackToFront, const FVector& Eye)
{
    ScratchDraws.Reset(DrawIndices.Num());
    for (int32 DrawIndex : DrawIndices)
    {
        const FFXSceneGeometryStream::FDrawRange& Draw = Frame.Draws[DrawIndex];
        ScratchDraws.Add({ Draw.FirstVertex, Draw.VertexCount, Draw.bHasVertexColor });
    }

    return Fill(Frame, ScratchDraws, bSortBackToFront, Eye, WeldByGroupKey.FindOrAdd(GroupKey));
}

int32 FFXSceneGeometryAssembler::Fill(
    const FFXSceneGeometryStream::FFrame& Frame, TArrayView<const FDrawSpan> Draws,
    bool bSortBackToFront, const FVector& Eye, FWeldTopology& Weld)
{
    ScratchPositions.Reset();
    ScratchIndices.Reset();
    ScratchUVs.Reset();
    ScratchNormals.Reset();
    ScratchColors.Reset();
    ScratchTangents.Reset();

    const FQuat Rotation = FFXWorldTransform::Rotation();
    constexpr float PositionScale = FFXWorldTransform::PositionScale;

    const FLinearColor NeutralColor(0.5f, 0.5f, 0.5f, 1.0f);

    const auto AppendRange = [&](int32 FirstVertex, int32 RangeCount, bool bHasVertexColor)
    {
        const int32 Usable = (RangeCount / 3) * 3;
        for (int32 v = 0; v < Usable; ++v)
        {
            const int32 i = FirstVertex + v;

            const FVector3f& P = Frame.PositionAt(i);
            const FVector Position = Rotation.RotateVector(
                FVector(P.X * PositionScale, P.Y * PositionScale, P.Z * PositionScale));
            ScratchPositions.Emplace(Position);

            const FVector2f& UV = Frame.UvAt(i);
            ScratchUVs.Emplace(UV.X, UV.Y);

            if (bHasVertexColor)
            {
                const FVector3f& C = Frame.ColorAt(i);
                ScratchColors.Emplace(C.X, C.Y, C.Z, 1.0f);
            }
            else
            {
                ScratchColors.Add(NeutralColor);
            }
        }
    };

    for (const FDrawSpan& Draw : Draws)
    {
        AppendRange(static_cast<int32>(Draw.FirstVertex), static_cast<int32>(Draw.VertexCount),
                    Draw.bHasVertexColor);
    }

    const int32 EmittedVertices = ScratchPositions.Num();
    if (EmittedVertices < 3)
    {
        return 0;
    }

    // Bot: Captured winding reads back-facing in UE5, and FFXWorldTransform's mirror reverses facing
    // once more - the two cancel. If the map's sign ever changes, reverse the winding here.
    const int32 TriangleCount = EmittedVertices / 3;

    // Bot: Nothing sorts triangles within a section, so a self-overlapping translucent surface would
    // draw in buffer order.
    if (bSortBackToFront && TriangleCount > 1)
    {
        ScratchTriangleOrder.Reset(TriangleCount);
        ScratchTriangleDepth.Reset(TriangleCount);

        for (int32 Triangle = 0; Triangle < TriangleCount; ++Triangle)
        {
            const int32 Base = Triangle * 3;
            const FVector Centroid =
                (ScratchPositions[Base] + ScratchPositions[Base + 1] + ScratchPositions[Base + 2]) / 3.0;

            ScratchTriangleDepth.Add(FVector::DistSquared(Centroid, Eye));
            ScratchTriangleOrder.Add(Triangle);
        }

        Algo::Sort(ScratchTriangleOrder, [this](int32 A, int32 B)
        {
            return ScratchTriangleDepth[A] > ScratchTriangleDepth[B];
        });

        for (int32 Triangle : ScratchTriangleOrder)
        {
            const int32 Base = Triangle * 3;
            ScratchIndices.Add(Base + 0);
            ScratchIndices.Add(Base + 1);
            ScratchIndices.Add(Base + 2);
        }
    }
    else
    {
        for (int32 Triangle = 0; Triangle < TriangleCount; ++Triangle)
        {
            const int32 Base = Triangle * 3;
            ScratchIndices.Add(Base + 0);
            ScratchIndices.Add(Base + 1);
            ScratchIndices.Add(Base + 2);
        }
    }

    GenerateNormals(Weld);

    return EmittedVertices;
}

void FFXSceneGeometryAssembler::GenerateNormals(FWeldTopology& Weld)
{
    const int32 VertexCount = ScratchPositions.Num();
    const int32 TriangleCount = ScratchIndices.Num() / 3;
    if (VertexCount < 3 || TriangleCount == 0)
    {
        return;
    }

    constexpr uint64 kWeldRefreshRebuilds = 300;

    if (Weld.GroupIndexByVertex.Num() != VertexCount ||
        RebuildCounter - Weld.BuiltAtRebuild > kWeldRefreshRebuilds)
    {
        TMap<FVector, int32> GroupByPosition;
        GroupByPosition.Reserve(VertexCount);

        Weld.GroupIndexByVertex.SetNumUninitialized(VertexCount);
        Weld.GroupCount = 0;

        for (int32 Index = 0; Index < VertexCount; ++Index)
        {
            int32* Existing = GroupByPosition.Find(ScratchPositions[Index]);
            if (!Existing)
            {
                Existing = &GroupByPosition.Add(ScratchPositions[Index], Weld.GroupCount++);
            }
            Weld.GroupIndexByVertex[Index] = *Existing;
        }

        Weld.BuiltAtRebuild = RebuildCounter;
    }

    ScratchNormals.SetNumZeroed(VertexCount);
    ScratchFaceNormals.SetNumUninitialized(TriangleCount);
    ScratchWeldAccumulators.Reset();
    ScratchWeldAccumulators.SetNumZeroed(Weld.GroupCount);

    for (int32 Triangle = 0; Triangle < TriangleCount; ++Triangle)
    {
        const int32 I0 = ScratchIndices[Triangle * 3 + 0];
        const int32 I1 = ScratchIndices[Triangle * 3 + 1];
        const int32 I2 = ScratchIndices[Triangle * 3 + 2];

        const FVector Weighted = FVector::CrossProduct(
            ScratchPositions[I2] - ScratchPositions[I0],
            ScratchPositions[I1] - ScratchPositions[I0]);
        ScratchFaceNormals[Triangle] = Weighted;

        ScratchWeldAccumulators[Weld.GroupIndexByVertex[I0]] += Weighted;
        ScratchWeldAccumulators[Weld.GroupIndexByVertex[I1]] += Weighted;
        ScratchWeldAccumulators[Weld.GroupIndexByVertex[I2]] += Weighted;
    }

    const double CreaseThreshold = FMath::Cos(FMath::DegreesToRadians(SmoothingAngle));

    for (int32 Triangle = 0; Triangle < TriangleCount; ++Triangle)
    {
        const FVector FaceNormal = ScratchFaceNormals[Triangle].GetSafeNormal();

        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            const int32 Index = ScratchIndices[Triangle * 3 + Corner];

            FVector Smoothed = ScratchWeldAccumulators[Weld.GroupIndexByVertex[Index]].GetSafeNormal();
            if (Smoothed.IsNearlyZero() || FVector::DotProduct(Smoothed, FaceNormal) < CreaseThreshold)
            {
                Smoothed = FaceNormal;
            }

            ScratchNormals[Index] = Smoothed;
        }
    }
}
