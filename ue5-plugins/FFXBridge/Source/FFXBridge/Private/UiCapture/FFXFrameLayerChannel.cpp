#include "UiCapture/FFXFrameLayerChannel.h"

void FFXFrameLayerChannel::Open()
{
    Channel.Open(FFX_FRAME_LAYERS_MEMORY_NAME, FFX_FRAME_LAYERS_MEMORY_SIZE, false);
}

void FFXFrameLayerChannel::Close()
{
    Channel.Close();
}

void FFXFrameLayerChannel::ReadRecord(uint32 Index, FFXFrameLayerList& Out) const
{
    const int32 At = FFXFrameLayerOffsets::Records + Index * FFXFrameLayerOffsets::RecordStride;

    Out.FrameId = Channel.ReadUInt32(At + FFXFrameLayerOffsets::FrameId);
    Out.Count   = FMath::Min<int32>(Channel.ReadByte(At + FFXFrameLayerOffsets::Count), FFXFrameLayerList::Capacity);
    Out.SceneEntry = static_cast<int8>(Channel.ReadByte(At + FFXFrameLayerOffsets::SceneEntry));
    Out.bSceneTransparentDrawn = Channel.ReadByte(At + FFXFrameLayerOffsets::SceneTransparent) != 0;
    Out.Session    = Channel.ReadUInt32(At + FFXFrameLayerOffsets::Session);
    Out.Size = FIntPoint(Channel.ReadUInt16(At + FFXFrameLayerOffsets::Width), Channel.ReadUInt16(At + FFXFrameLayerOffsets::Height));
    Out.ScreenGeneration = Channel.ReadUInt16(At + FFXFrameLayerOffsets::ScreenGeneration);

    for (int32 LayerIndex = 0; LayerIndex < Out.Count; ++LayerIndex)
    {
        const int32 LayerAt = At + FFXFrameLayerOffsets::Layers + LayerIndex * FFXFrameLayerOffsets::LayerStride;

        FFXFrameLayer& Layer = Out.Layers[LayerIndex];
        Layer.Kind       = static_cast<EFFXFrameLayerKind>(Channel.ReadByte(LayerAt + 0));
        Layer.Texture    = static_cast<int8>(Channel.ReadByte(LayerAt + 1));
        Layer.ColourBlend  = Channel.ReadByte(LayerAt + 2);
        Layer.Colour = FLinearColor(
            Channel.ReadFloat(LayerAt + 4),
            Channel.ReadFloat(LayerAt + 8),
            Channel.ReadFloat(LayerAt + 12),
            Channel.ReadFloat(LayerAt + 16));
        Layer.Source      = static_cast<EFFXHeldFrame>(Channel.ReadByte(LayerAt + 3));
        Layer.Destination = static_cast<EFFXHeldFrame>(Channel.ReadByte(LayerAt + 20));
        Layer.Run = Channel.ReadByte(LayerAt + 21);
        Layer.Sampling.Scale      = FVector2f(Channel.ReadFloat(LayerAt + 24), Channel.ReadFloat(LayerAt + 28));
        Layer.Sampling.Bias       = FVector2f(Channel.ReadFloat(LayerAt + 32), Channel.ReadFloat(LayerAt + 36));
        Layer.Sampling.AlphaFloor = Channel.ReadFloat(LayerAt + 40);
    }
}

bool FFXFrameLayerChannel::IsStillWritten(uint32 Sequence) const
{
    FPlatformMisc::MemoryBarrier();
    const uint32 WriteCountAfter = Channel.ReadUInt32(FFXFrameLayerOffsets::WriteCount);
    return WriteCountAfter - Sequence < FFX_FRAME_LAYERS_CAPACITY;
}

bool FFXFrameLayerChannel::TryGet(uint32 FrameId, FFXFrameLayerList& Out) const
{
    if (!Channel.IsOpen()) return false;

    const uint32 WriteCount = Channel.ReadUInt32(FFXFrameLayerOffsets::WriteCount);
    FPlatformMisc::MemoryBarrier();

    // Bot: The slot at WriteCount is the one the mod may be writing, so the newest 15 records are the readable ones.
    const uint32 Available = FMath::Min(WriteCount, FFX_FRAME_LAYERS_CAPACITY - 1);

    for (uint32 Back = 0; Back < Available; ++Back)
    {
        const uint32 Sequence = WriteCount - 1 - Back;
        const uint32 Index = Sequence % FFX_FRAME_LAYERS_CAPACITY;
        const int32 At = FFXFrameLayerOffsets::Records + Index * FFXFrameLayerOffsets::RecordStride;

        if (Channel.ReadUInt32(At + FFXFrameLayerOffsets::FrameId) != FrameId) continue;

        ReadRecord(Index, Out);
        return IsStillWritten(Sequence) && Out.FrameId == FrameId;
    }

    return false;
}

bool FFXFrameLayerChannel::HasPassed(uint32 FrameId) const
{
    if (!Channel.IsOpen()) return false;

    const uint32 WriteCount = Channel.ReadUInt32(FFXFrameLayerOffsets::WriteCount);
    FPlatformMisc::MemoryBarrier();
    if (WriteCount == 0) return false;

    const uint32 Index = (WriteCount - 1) % FFX_FRAME_LAYERS_CAPACITY;
    const uint32 Newest = Channel.ReadUInt32(FFXFrameLayerOffsets::Records + Index * FFXFrameLayerOffsets::RecordStride + FFXFrameLayerOffsets::FrameId);
    return static_cast<int32>(Newest - FrameId) > 0;
}
