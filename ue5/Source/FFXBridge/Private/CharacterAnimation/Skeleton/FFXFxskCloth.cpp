#include "CharacterAnimation/Skeleton/FFXFxskCloth.h"

#include "CharacterAnimation/Skeleton/FFXClothData.h"
#include "CharacterAnimation/Skeleton/FFXFxskReader.h"

namespace
{
    FVector3f ReadVector(FFXFxsk::FReader& Reader)
    {
        const float X = Reader.Read<float>();
        const float Y = Reader.Read<float>();
        return FVector3f(X, Y, Reader.Read<float>());
    }

    void ReadPatch(FFXFxsk::FReader& Reader, FFFXClothData::FPatch& Out)
    {
        Out.Part          = Reader.Read<uint16>();
        Out.Bone          = Reader.Read<uint16>();
        Out.Gravity       = Reader.Read<float>();
        Out.Retention     = Reader.Read<float>();
        Out.ColliderScale = Reader.Read<float>();
        Out.Tail          = Reader.Read<uint16>();
        Out.Pinned        = Reader.Read<uint16>();

        const int32 ParticleCount = Reader.Read<uint16>();
        for (int32 Index = 0; Index < ParticleCount && !Reader.bOverrun; ++Index) Out.Particles.Add(ReadVector(Reader));
        for (int32 Index = 0; Index < ParticleCount && !Reader.bOverrun; ++Index)
        {
            TArray<FFFXClothData::FInfluence>& Influences = Out.Skin.AddDefaulted_GetRef();
            const int32 InfluenceCount = Reader.Read<uint8>();
            for (int32 Influence = 0; Influence < InfluenceCount && !Reader.bOverrun; ++Influence)
            {
                const int32 Bone = Reader.Read<uint16>();
                Influences.Add({ Bone, Reader.Read<float>() });
            }
        }

        const int32 BonePointCount = Reader.Read<uint16>();
        for (int32 Index = 0; Index < BonePointCount && !Reader.bOverrun; ++Index)
        {
            FFFXClothData::FBonePoint& Point = Out.BonePoints.AddDefaulted_GetRef();
            Point.Bone   = Reader.Read<uint16>();
            Point.Offset = ReadVector(Reader);
        }

        const int32 ColliderCount = Reader.Read<uint16>();
        for (int32 Index = 0; Index < ColliderCount && !Reader.bOverrun; ++Index) Out.Colliders.Add(Reader.Read<uint16>());

        const int32 LinkCount = Reader.Read<uint16>();
        for (int32 Index = 0; Index < LinkCount && !Reader.bOverrun; ++Index)
        {
            FFFXClothData::FLink& Link = Out.Links.AddDefaulted_GetRef();
            Link.Type   = Reader.Read<uint8>();
            Link.A      = Reader.Read<uint16>();
            Link.B      = Reader.Read<uint16>();
            Link.Length = Reader.Read<float>();
        }

        const int32 TriangleCount = Reader.Read<uint16>();
        for (int32 Index = 0; Index < TriangleCount && !Reader.bOverrun; ++Index)
        {
            const int32 A = Reader.Read<uint16>();
            const int32 B = Reader.Read<uint16>();
            Out.Triangles.Emplace(A, B, Reader.Read<uint16>());
        }
    }
}

bool FFXFxsk::ReadCloth(FReader& Reader, FFFXClothData& Out)
{
    Out = FFFXClothData();
    Out.TrailVertical   = Reader.Read<float>();
    Out.TrailHorizontal = Reader.Read<float>();
    Out.TrailLimit      = Reader.Read<float>();

    const int32 ColliderCount = Reader.Read<uint16>();
    for (int32 Index = 0; Index < ColliderCount && !Reader.bOverrun; ++Index)
    {
        FFFXClothData::FCollider& Collider = Out.Colliders.AddDefaulted_GetRef();
        Collider.Shape      = static_cast<FFFXClothData::EShape>(Reader.Read<uint8>());
        Collider.Bone       = Reader.Read<uint16>();
        Collider.Radius     = Reader.Read<float>();
        Collider.AxisFactor = Reader.Read<float>();
        Collider.Centre     = ReadVector(Reader);
        Collider.Axis       = ReadVector(Reader);
    }

    const int32 PatchCount = Reader.Read<uint16>();
    for (int32 Index = 0; Index < PatchCount && !Reader.bOverrun; ++Index) ReadPatch(Reader, Out.Patches.AddDefaulted_GetRef());

    const int32 SegmentCount = Reader.Read<uint16>();
    for (int32 Index = 0; Index < SegmentCount && !Reader.bOverrun; ++Index)
    {
        FFFXClothData::FSegment& Segment = Out.Segments.AddDefaulted_GetRef();
        Segment.Mesh    = Reader.Read<uint16>();
        Segment.Segment = Reader.Read<uint16>();
        Segment.Patch   = Reader.Read<uint16>();

        const int32 VertexCount = Reader.Read<uint16>();
        for (int32 Vertex = 0; Vertex < VertexCount && !Reader.bOverrun; ++Vertex) Segment.Triangles.Add(Reader.Read<uint16>());
    }
    return !Reader.bOverrun;
}
