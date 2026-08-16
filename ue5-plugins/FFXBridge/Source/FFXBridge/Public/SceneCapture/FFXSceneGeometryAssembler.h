#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "SceneCapture/FFXSceneGeometryStream.h"

// Bot: Assembles draw ranges into renderable vertex arrays: FFX-to-UE transform, vertex colour
// pass-through, back-to-front triangle order for translucency, and welded smooth normals. One
// instance owns the scratch storage its callers read the result from.
class FFXBRIDGE_API FFXSceneGeometryAssembler
{
public:
    // Bot: One draw's contribution to a mesh. Accumulated across frames: FFX culls, so a segment
    // that was off camera at first build arrives later.
    struct FDrawSpan
    {
        uint32 FirstVertex     = 0;
        uint32 VertexCount     = 0;
        bool   bHasVertexColor = false;

        bool operator==(const FDrawSpan& Other) const
        {
            return FirstVertex == Other.FirstVertex && VertexCount == Other.VertexCount;
        }
    };

    struct FWeldTopology
    {
        TArray<int32> GroupIndexByVertex;
        int32  GroupCount      = 0;
        uint64 BuiltAtRebuild  = 0;
    };

    void SetSmoothingAngle(float Degrees) { SmoothingAngle = Degrees; }

    void BeginRebuild() { ++RebuildCounter; }

    void ForgetWeld(int64 GroupKey) { WeldByGroupKey.Remove(GroupKey); }

    // Assembles a group's draws with the weld topology cached per group key. Returns the vertex
    // count emitted into the scratch arrays, 0 when nothing usable was supplied.
    int32 Fill(const FFXSceneGeometryStream::FFrame& Frame, int64 GroupKey,
               TArrayView<const int32> DrawIndices, bool bSortBackToFront, const FVector& Eye);

    // Same assembly from explicit spans with caller-owned weld topology. The static path builds
    // each mesh once, so caching against the group key would collide with the sections sharing it.
    int32 Fill(const FFXSceneGeometryStream::FFrame& Frame, TArrayView<const FDrawSpan> Draws,
               bool bSortBackToFront, const FVector& Eye, FWeldTopology& Weld);

    const TArray<FVector>&          Positions() const { return ScratchPositions; }
    const TArray<int32>&            Indices()   const { return ScratchIndices; }
    const TArray<FVector>&          Normals()   const { return ScratchNormals; }
    const TArray<FVector2D>&        Uvs()       const { return ScratchUVs; }
    const TArray<FLinearColor>&     Colors()    const { return ScratchColors; }
    const TArray<FProcMeshTangent>& Tangents()  const { return ScratchTangents; }

private:
    void GenerateNormals(FWeldTopology& Weld);

    float  SmoothingAngle = 60.0f;
    uint64 RebuildCounter = 0;

    TMap<int64, FWeldTopology> WeldByGroupKey;

    TArray<FVector>          ScratchPositions;
    TArray<int32>            ScratchIndices;
    TArray<FVector>          ScratchNormals;
    TArray<FVector2D>        ScratchUVs;
    TArray<FLinearColor>     ScratchColors;
    TArray<FProcMeshTangent> ScratchTangents;
    TArray<FVector>          ScratchFaceNormals;
    TArray<FVector>          ScratchWeldAccumulators;

    TArray<FDrawSpan>        ScratchDraws;

    // Back-to-front triangle order for translucent sections, rebuilt with the section.
    TArray<int32>            ScratchTriangleOrder;
    TArray<double>           ScratchTriangleDepth;
};
