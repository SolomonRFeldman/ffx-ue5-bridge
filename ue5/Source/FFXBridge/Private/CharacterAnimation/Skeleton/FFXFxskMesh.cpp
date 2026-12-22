#include "CharacterAnimation/Skeleton/FFXFxskMesh.h"

#include "CharacterAnimation/Skeleton/FFXFxskReader.h"

namespace
{
    constexpr int32 MeshMatrixBytes = 0x40;
    constexpr int32 MeshIndexBytes  = 2;
    constexpr int32 MeshStreamBytes = 9;

    // Bot: Phyre names vertex streams only by pointer, so blocks are known by shape and place: every dumped
    // layout opens with position and normal, ends with skin weights and slots when skinned, and holds the
    // uv sets between. The first uv set is read.
    constexpr uint32 UVStride     = 8;
    constexpr uint8  UVStreamType = 1;

    struct FVertexBlocks
    {
        int32 Position = INDEX_NONE;
        int32 Normal   = INDEX_NONE;
        int32 UV       = INDEX_NONE;
        int32 Weights  = INDEX_NONE;
        int32 Slots    = INDEX_NONE;
    };

    struct FBlockRecord
    {
        uint32 Stride = 0;
        uint8  StreamType = 0;
        int64  Offset = 0;
    };

    struct FSegmentRecord
    {
        TArray<int32> JointBySlot;
        int32 VertexCount = 0;
        int32 IndexCount = 0;
        int64 IndexOffset = 0;
        TArray<FBlockRecord, TInlineAllocator<8>> Blocks;
    };

    template <typename T>
    void CopyElements(const TArray<uint8>& Bytes, int64 Offset, int32 Count, TArray<T>& Out)
    {
        Out.SetNumUninitialized(Count);
        FMemory::Memcpy(Out.GetData(), Bytes.GetData() + Offset, int64(Count) * sizeof(T));
    }

    FVertexBlocks FindVertexBlocks(const FSegmentRecord& Record)
    {
        const bool  bSkinned = !Record.JointBySlot.IsEmpty();
        const int32 Last     = Record.Blocks.Num() - 1;

        FVertexBlocks Found = { 0, 1, INDEX_NONE, bSkinned ? Last - 1 : INDEX_NONE, bSkinned ? Last : INDEX_NONE };
        const int32 SkinStart = bSkinned ? Last - 1 : Record.Blocks.Num();
        for (int32 Block = 2; Block < SkinStart && Found.UV == INDEX_NONE; ++Block)
        {
            if (Record.Blocks[Block].Stride == UVStride && Record.Blocks[Block].StreamType == UVStreamType) Found.UV = Block;
        }
        return Found;
    }

    void DecodeSegment(const TArray<uint8>& Bytes, const FSegmentRecord& Record, FFFXMeshSegment& Out)
    {
        const FVertexBlocks Found = FindVertexBlocks(Record);
        const int32 VertexCount = Record.VertexCount;

        CopyElements(Bytes, Record.Blocks[Found.Position].Offset, VertexCount, Out.Positions);
        CopyElements(Bytes, Record.Blocks[Found.Normal].Offset, VertexCount, Out.Normals);
        CopyElements(Bytes, Record.IndexOffset, Record.IndexCount, Out.Indices);

        if (Found.UV != INDEX_NONE) CopyElements(Bytes, Record.Blocks[Found.UV].Offset, VertexCount, Out.UVs);
        else                        Out.UVs.Init(FVector2f::ZeroVector, VertexCount);

        if (Found.Slots == INDEX_NONE) return;

        CopyElements(Bytes, Record.Blocks[Found.Weights].Offset, VertexCount, Out.Weights);

        const uint8* Slots = Bytes.GetData() + Record.Blocks[Found.Slots].Offset;
        Out.Joints.SetNumUninitialized(VertexCount);
        for (int32 Vertex = 0; Vertex < VertexCount; ++Vertex)
        {
            for (int32 Influence = 0; Influence < 4; ++Influence) Out.Joints[Vertex][Influence] = Record.JointBySlot[Slots[Vertex * 4 + Influence]];
        }
    }

    void ReadMeshJoints(FFXFxsk::FReader& Reader, TArray<FFFXSkeletonJoint>& OutJoints)
    {
        const int32 JointCount = Reader.Read<int32>();
        OutJoints.Reset(JointCount);
        for (int32 Joint = 0; Joint < JointCount; ++Joint)
        {
            FFFXSkeletonJoint& Out = OutJoints.AddDefaulted_GetRef();
            Out.Name        = Reader.ReadString();
            Out.ParentIndex = Reader.Read<int32>();
            Out.BindLocal   = Reader.ReadMatrix();
        }
    }
}

void FFXFxsk::FMesh::Read(FReader& Reader, bool bDecodeGeometry)
{
    SegmentModes.Reset();
    Segments.Reset();

    Reader.ReadString();
    ReadMeshJoints(Reader, Joints);

    Reader.Skip(int64(Reader.Read<int32>()) * MeshMatrixBytes);

    const int32 SegmentCount = Reader.Read<int32>();
    for (int32 Segment = 0; Segment < SegmentCount; ++Segment)
    {
        Reader.Skip(sizeof(uint32) + sizeof(int32));
        SegmentModes.Add(Reader.Read<int32>());

        FSegmentRecord Record;
        const int32 SkinBoneCount = Reader.Read<int32>();
        for (int32 Bone = 0; Bone < SkinBoneCount; ++Bone)
        {
            const uint16 Joint = Reader.Read<uint16>();
            Reader.Read<uint16>();

            Joints[Joint].bWeighted = true;
            Record.JointBySlot.Add(Joint);
        }

        Record.VertexCount = Reader.Read<int32>();
        Record.IndexCount  = Reader.Read<int32>();
        Record.IndexOffset = Reader.Cursor;
        Reader.Skip(int64(Record.IndexCount) * MeshIndexBytes);

        const int32 BlockCount = Reader.Read<int32>();
        for (int32 Block = 0; Block < BlockCount; ++Block)
        {
            FBlockRecord& Found = Record.Blocks.AddDefaulted_GetRef();
            Found.Stride = Reader.Read<uint32>();
            Reader.Read<uint32>();

            const int32 StreamCount = Reader.Read<int32>();
            for (int32 Stream = 0; Stream < StreamCount; ++Stream)
            {
                Found.StreamType = Reader.Read<uint8>();
                Reader.Skip(MeshStreamBytes - sizeof(uint8));
            }

            const int32 Length = Reader.Read<int32>();
            Found.Offset = Reader.Cursor;
            Reader.Skip(Length);
        }

        if (Reader.bOverrun) return;
        if (bDecodeGeometry) DecodeSegment(Reader.Bytes, Record, Segments.AddDefaulted_GetRef());
    }
}
