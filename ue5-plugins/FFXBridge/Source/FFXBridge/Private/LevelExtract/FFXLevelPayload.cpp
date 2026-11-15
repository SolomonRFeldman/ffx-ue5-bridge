#include "LevelExtract/FFXLevelPayload.h"

#include "Misc/FileHelper.h"

namespace
{
    constexpr uint32 PayloadMagic   = 0x564C5846; // 'FXLV'
    constexpr uint32 PayloadVersion = 3;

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

        // Bot: Every record takes at least a byte, so a count above this is a corrupt file.
        int64 Remaining() const { return Bytes.Num() - Offset; }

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

    const uint32 Version = Reader.Read<uint32>();
    if (Version != PayloadVersion)
    {
        Error = FString::Printf(TEXT("payload version %u, this plugin reads only version %u - deploy the mod and plugin from the same checkout"),
                                Version, PayloadVersion);
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [level extract] %s: %s"), *FilePath, *Error);
        return false;
    }

    Out.ClusterPath = Reader.ReadString();

    const int32 ObjectCount = Reader.Read<int32>();
    if (Reader.HasFailed() || ObjectCount < 0 || ObjectCount > Reader.Remaining()) { Error = TEXT("bad object count"); return false; }

    Out.Objects.Reserve(ObjectCount);

    for (int32 o = 0; o < ObjectCount; ++o)
    {
        FFXLevelObject& Object = Out.Objects.AddDefaulted_GetRef();
        Object.Name = Reader.ReadString();

        const int32 SegmentCount = Reader.Read<int32>();
        if (Reader.HasFailed() || SegmentCount < 0 || SegmentCount > Reader.Remaining()) { Error = TEXT("bad segment count"); return false; }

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

    const int32 FieldEffectEntryCount = Reader.Read<int32>();
    if (Reader.HasFailed() || FieldEffectEntryCount < 0 || FieldEffectEntryCount > Reader.Remaining()) { Error = TEXT("bad field effect entry count"); return false; }

    Out.FieldEffectEntries.Reserve(FieldEffectEntryCount);

    for (int32 e = 0; e < FieldEffectEntryCount; ++e)
    {
        FFXLevelFieldEffectEntry& Entry = Out.FieldEffectEntries.AddDefaulted_GetRef();
        Entry.EntryIndex = Reader.Read<uint16>();
        Entry.Definition = Reader.Read<uint64>();
        Entry.Reach      = Reader.Read<uint16>();
        Entry.ScriptId   = Reader.Read<uint16>();
        Entry.Position   = Reader.Read<FVector3f>();
        Entry.Rotation   = Reader.Read<FVector3f>();
        Entry.Scale      = Reader.Read<FVector3f>();
        Entry.Kind       = Reader.ReadString();

        const uint16 ModelCount = Reader.Read<uint16>();
        for (uint16 m = 0; m < ModelCount && !Reader.HasFailed(); ++m) Entry.Models.Add(Reader.ReadString());

        if (Reader.HasFailed())
        {
            Error = FString::Printf(TEXT("truncated field effect entry %d"), e);
            return false;
        }
    }

    if (!Reader.AtEnd())
    {
        Error = TEXT("trailing bytes after last field effect entry");
        return false;
    }

    return true;
}
