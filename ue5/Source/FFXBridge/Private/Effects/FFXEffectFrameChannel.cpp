#include "Effects/FFXEffectFrameChannel.h"

namespace
{
    constexpr TCHAR EffectFrameMemoryName[] = TEXT("FFX_UE5_EffectFrames");
    constexpr uint32 RecordCapacity = 8;
    constexpr int32 MaxDraws = 4096;

    // Bot: EffectFrameChannel.Draw in the mod.
    struct FFFXEffectDrawWire
    {
        uint32 FirstVertex;
        uint32 VertexCount;
        int32  TextureId;
        uint32 Effect;
        uint32 LayerRun;
        int32  EntryOnBone;
        float  SoftParticle[3];
        FLinearColor EffectConstants[FFXEffectDraw::EffectConstantBlocks];
    };
    static_assert(sizeof(FFFXEffectDrawWire) == 84);

    constexpr int32 OffsetWriteCount = 0;
    constexpr int32 OffsetRecords    = 16;

    constexpr int32 OffsetFrameId   = 0;
    constexpr int32 OffsetSession   = 4;
    constexpr int32 OffsetEntry     = 8;
    constexpr int32 OffsetDrawCount = 12;
    constexpr int32 OffsetHasCamera = 16;
    constexpr int32 EffectFrameOffsetRows      = 20;
    constexpr int32 OffsetCamera    = 24;
    constexpr int32 OffsetDraws     = 256;

    constexpr int32 EffectFrameRecordStride = OffsetDraws + MaxDraws * sizeof(FFFXEffectDrawWire);
    constexpr int32 EffectFrameMemorySize   = OffsetRecords + RecordCapacity * EffectFrameRecordStride;

    int32 EffectRecordAt(uint32 Sequence) { return OffsetRecords + (Sequence % RecordCapacity) * EffectFrameRecordStride; }
}

void FFXEffectFrameChannel::Open()
{
    Channel.Open(EffectFrameMemoryName, EffectFrameMemorySize, false);
}

void FFXEffectFrameChannel::ReadRecord(int32 At, FFXEffectFrame& Out) const
{
    Out.FrameId     = Channel.ReadUInt32(At + OffsetFrameId);
    Out.Session     = Channel.ReadUInt32(At + OffsetSession);
    Out.VertexEntry = static_cast<int32>(Channel.ReadUInt32(At + OffsetEntry));
    Out.VertexRows  = Channel.ReadUInt32(At + EffectFrameOffsetRows);
    Out.bHasCamera  = Channel.ReadUInt32(At + OffsetHasCamera) != 0;
    Channel.ReadBytes(At + OffsetCamera, reinterpret_cast<uint8*>(Out.CameraBlock), sizeof(Out.CameraBlock));

    const int32 DrawCount = FMath::Min<int32>(Channel.ReadUInt32(At + OffsetDrawCount), MaxDraws);
    Out.Draws.Reset(DrawCount);
    for (int32 Index = 0; Index < DrawCount; ++Index)
    {
        FFFXEffectDrawWire Wire;
        Channel.ReadBytes(At + OffsetDraws + Index * sizeof(Wire), reinterpret_cast<uint8*>(&Wire), sizeof(Wire));

        FFXEffectFrameDraw& Draw = Out.Draws.AddDefaulted_GetRef();
        Draw.FirstVertex = Wire.FirstVertex;
        Draw.VertexCount = Wire.VertexCount;
        Draw.TextureId   = Wire.TextureId;
        Draw.Effect      = FFXEffectDraw::FromWireBits(Wire.Effect, Wire.SoftParticle, Wire.EffectConstants);
        Draw.LayerRun    = static_cast<uint8>(Wire.LayerRun);
        Draw.EntryOnBone = Wire.EntryOnBone;
    }
}

bool FFXEffectFrameChannel::TryGet(uint32 FrameId, FFXEffectFrame& Out) const
{
    if (!Channel.IsOpen()) return false;

    const uint32 WriteCount = Channel.ReadUInt32(OffsetWriteCount);
    FPlatformMisc::MemoryBarrier();

    // Bot: The slot at WriteCount is the one the mod may be writing.
    const uint32 Available = FMath::Min(WriteCount, RecordCapacity - 1);
    for (uint32 Back = 0; Back < Available; ++Back)
    {
        const uint32 Sequence = WriteCount - 1 - Back;
        const int32 At = EffectRecordAt(Sequence);
        if (Channel.ReadUInt32(At + OffsetFrameId) != FrameId) continue;

        ReadRecord(At, Out);
        FPlatformMisc::MemoryBarrier();
        return Channel.ReadUInt32(OffsetWriteCount) - Sequence < RecordCapacity && Out.FrameId == FrameId;
    }
    return false;
}

bool FFXEffectFrameChannel::HasPassed(uint32 FrameId) const
{
    if (!Channel.IsOpen()) return false;

    const uint32 WriteCount = Channel.ReadUInt32(OffsetWriteCount);
    FPlatformMisc::MemoryBarrier();
    if (WriteCount == 0) return false;

    const uint32 Newest = Channel.ReadUInt32(EffectRecordAt(WriteCount - 1) + OffsetFrameId);
    return static_cast<int32>(Newest - FrameId) > 0;
}
