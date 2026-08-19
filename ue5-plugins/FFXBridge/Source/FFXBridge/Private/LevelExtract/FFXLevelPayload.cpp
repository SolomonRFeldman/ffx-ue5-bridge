#include "LevelExtract/FFXLevelPayload.h"

#include "Misc/FileHelper.h"

namespace
{
    constexpr uint32 PayloadMagic   = 0x564C5846; // 'FXLV'
    constexpr uint32 PayloadVersion = 1;

    constexpr uint32 FlagNormals = 1;
    constexpr uint32 FlagColours = 2;
    constexpr uint32 FlagUvs     = 4;

    // Bot: A bounds-checked forward reader; every read fails loud instead of running off the file.
    class FPayloadReader
    {
    public:
        explicit FPayloadReader(const TArray<uint8>& InBytes) : Bytes(InBytes) {}

        bool HasFailed() const { return bFailed; }
        bool AtEnd() const { return Offset == Bytes.Num(); }

        template <typename T>
        T Read()
        {
            T Value{};
            ReadInto(&Value, sizeof(T));
            return Value;
        }

        FString ReadString()
        {
            const uint16 Length = Read<uint16>();
            if (!Ensure(Length)) return FString();

            const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Bytes.GetData() + Offset), Length);
            Offset += Length;
            return FString::ConstructFromPtrSize(Converted.Get(), Converted.Length());
        }

        template <typename T>
        bool ReadArray(TArray<T>& Out, int32 Count)
        {
            const int64 ByteCount = static_cast<int64>(Count) * sizeof(T);
            if (Count < 0 || !Ensure(ByteCount)) return false;

            Out.SetNumUninitialized(Count);
            ReadInto(Out.GetData(), ByteCount);
            return !bFailed;
        }

    private:
        void ReadInto(void* Dest, int64 Count)
        {
            if (!Ensure(Count)) { FMemory::Memzero(Dest, Count); return; }
            FMemory::Memcpy(Dest, Bytes.GetData() + Offset, Count);
            Offset += Count;
        }

        bool Ensure(int64 Count)
        {
            if (bFailed || Count < 0 || Offset + Count > Bytes.Num()) { bFailed = true; return false; }
            return true;
        }

        const TArray<uint8>& Bytes;
        int64 Offset = 0;
        bool bFailed = false;
    };
}

bool FFXLevelPayload::Load(const FString& FilePath, FFXLevelPayload& Out, FString& Error)
{
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *FilePath))
    {
        Error = FString::Printf(TEXT("cannot read %s"), *FilePath);
        return false;
    }

    FPayloadReader Reader(Bytes);

    if (Reader.Read<uint32>() != PayloadMagic)   { Error = TEXT("bad magic");   return false; }
    if (Reader.Read<uint32>() != PayloadVersion) { Error = TEXT("bad version"); return false; }

    Out.ClusterPath = Reader.ReadString();

    const int32 ObjectCount = Reader.Read<int32>();
    if (Reader.HasFailed() || ObjectCount < 0) { Error = TEXT("bad object count"); return false; }

    Out.Objects.Reserve(ObjectCount);

    for (int32 o = 0; o < ObjectCount; ++o)
    {
        FFXLevelObject& Object = Out.Objects.AddDefaulted_GetRef();
        Object.Name = Reader.ReadString();

        const int32 SegmentCount = Reader.Read<int32>();
        if (Reader.HasFailed() || SegmentCount < 0) { Error = TEXT("bad segment count"); return false; }

        Object.Segments.Reserve(SegmentCount);

        for (int32 s = 0; s < SegmentCount; ++s)
        {
            FFXLevelSegment& Segment = Object.Segments.AddDefaulted_GetRef();

            Segment.MaterialIndex   = Reader.Read<uint32>();
            const int32 VertexCount = Reader.Read<int32>();
            const int32 IndexCount  = Reader.Read<int32>();
            const uint32 Flags      = Reader.Read<uint32>();

            bool bOk = Reader.ReadArray(Segment.Positions, VertexCount);
            if (bOk && (Flags & FlagNormals)) bOk = Reader.ReadArray(Segment.Normals, VertexCount);
            if (bOk && (Flags & FlagColours)) bOk = Reader.ReadArray(Segment.Colours, VertexCount);
            if (bOk && (Flags & FlagUvs))     bOk = Reader.ReadArray(Segment.Uvs, VertexCount);
            if (bOk)                          bOk = Reader.ReadArray(Segment.Indices, IndexCount);

            if (!bOk)
            {
                Error = FString::Printf(TEXT("truncated segment %d of object %d ('%s')"), s, o, *Object.Name);
                return false;
            }
        }
    }

    if (!Reader.AtEnd())
    {
        Error = TEXT("trailing bytes after last object");
        return false;
    }

    return true;
}
