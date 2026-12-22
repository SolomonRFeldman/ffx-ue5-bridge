#include "Realization/FFXMikkTangents.h"

#include "mikktspace.h"

namespace
{
    // Bot: MikkTSpace answers per triangle corner; corners sharing a vertex are summed into it.
    struct FMesh
    {
        const TArray<FVector3f>& Positions;
        const TArray<FVector3f>& Normals;
        const TArray<FVector2f>& UVs;
        const TArray<uint32>& Indices;
        TArray<FVector3f> TangentSums;
        TArray<float> SignSums;
    };

    FMesh& MeshOf(const SMikkTSpaceContext* Context) { return *static_cast<FMesh*>(Context->m_pUserData); }
    uint32 VertexOf(const SMikkTSpaceContext* Context, int Face, int Corner) { return MeshOf(Context).Indices[Face * 3 + Corner]; }

    int NumFaces(const SMikkTSpaceContext* Context) { return MeshOf(Context).Indices.Num() / 3; }
    int NumCorners(const SMikkTSpaceContext*, const int) { return 3; }

    void Position(const SMikkTSpaceContext* Context, float Out[], const int Face, const int Corner)
    {
        const FVector3f& Value = MeshOf(Context).Positions[VertexOf(Context, Face, Corner)];
        Out[0] = Value.X; Out[1] = Value.Y; Out[2] = Value.Z;
    }

    void Normal(const SMikkTSpaceContext* Context, float Out[], const int Face, const int Corner)
    {
        const FVector3f& Value = MeshOf(Context).Normals[VertexOf(Context, Face, Corner)];
        Out[0] = Value.X; Out[1] = Value.Y; Out[2] = Value.Z;
    }

    void TexCoord(const SMikkTSpaceContext* Context, float Out[], const int Face, const int Corner)
    {
        const FVector2f& Value = MeshOf(Context).UVs[VertexOf(Context, Face, Corner)];
        Out[0] = Value.X; Out[1] = Value.Y;
    }

    void SetTangent(const SMikkTSpaceContext* Context, const float Tangent[], const float BitangentSign, const int Face, const int Corner)
    {
        FMesh& Mesh = MeshOf(Context);
        const uint32 Vertex = VertexOf(Context, Face, Corner);
        Mesh.TangentSums[Vertex] += FVector3f(Tangent[0], Tangent[1], Tangent[2]);
        Mesh.SignSums[Vertex] += BitangentSign;
    }

    FVector3f AnyPerpendicular(const FVector3f& Normal)
    {
        const FVector3f Axis = FMath::Abs(Normal.Z) < 0.9f ? FVector3f::UnitZ() : FVector3f::UnitX();
        return FVector3f::CrossProduct(Axis, Normal).GetSafeNormal();
    }
}

TArray<FVector4> FFXMikkTangents::Compute(const TArray<FVector3f>& Positions, const TArray<FVector3f>& Normals, const TArray<FVector2f>& UVs,
                                          const TArray<uint32>& Indices)
{
    FMesh Mesh{ Positions, Normals, UVs, Indices };
    Mesh.TangentSums.SetNumZeroed(Positions.Num());
    Mesh.SignSums.SetNumZeroed(Positions.Num());

    SMikkTSpaceInterface Interface = {};
    Interface.m_getNumFaces = NumFaces;
    Interface.m_getNumVerticesOfFace = NumCorners;
    Interface.m_getPosition = Position;
    Interface.m_getNormal = Normal;
    Interface.m_getTexCoord = TexCoord;
    Interface.m_setTSpaceBasic = SetTangent;

    SMikkTSpaceContext Context = {};
    Context.m_pInterface = &Interface;
    Context.m_pUserData = &Mesh;
    genTangSpaceDefault(&Context);

    TArray<FVector4> Tangents;
    Tangents.Reserve(Positions.Num());
    for (int32 Vertex = 0; Vertex < Positions.Num(); ++Vertex)
    {
        const FVector3f& Normal = Normals[Vertex];
        FVector3f Tangent = Mesh.TangentSums[Vertex] - Normal * FVector3f::DotProduct(Normal, Mesh.TangentSums[Vertex]);
        Tangent = Tangent.IsNearlyZero() ? AnyPerpendicular(Normal) : Tangent.GetUnsafeNormal();
        // Bot: UE's import stores the bitangent as -(sign * cross(normal, tangent)); glTFRuntime builds it as w * cross.
        const float Handedness = Mesh.SignSums[Vertex] < 0.0f ? 1.0f : -1.0f;
        Tangents.Add(FVector4(Tangent.X, Tangent.Y, Tangent.Z, Handedness));
    }
    return Tangents;
}
