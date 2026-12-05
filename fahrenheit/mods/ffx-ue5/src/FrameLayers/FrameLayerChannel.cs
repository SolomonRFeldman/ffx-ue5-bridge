using System.IO.MemoryMappedFiles;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes each frame's layer list, stamped with the frameId the mirror stamps its pixels with, so UE5 composes
// the frame it shows layer by layer, and the pool entries holding its pixels, under the session naming them. Layout must
// match FFXFrameLayerChannel in FFXBridge.
internal sealed class FrameLayerChannel
{
    public const string MmfName = "FFX_UE5_FrameLayers";
    public const int    MmfSize = 32768;

    private const int  OffsetWriteCount = 0;
    private const int  OffsetRecords    = 16;
    private const int  RecordStride     = 1556;
    private const uint RecordCapacity   = 16;

    private const int OffsetFrameId    = 0;
    private const int OffsetCount      = 4;
    private const int OffsetSceneEntry = 5;
    private const int OffsetScreenGen  = 6;
    private const int OffsetSession    = 8;
    private const int OffsetWidth      = 12;
    private const int OffsetHeight     = 14;
    private const int OffsetSceneTransparent = 16;
    private const int OffsetLayers     = 20;
    private const int LayerStride      = 48;

    private readonly SharedMemoryChannel _channel = new();

    private uint _writeCount;

    public void Open(FhLogger logger) =>
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);

    // Bot: width x height is the size every mirror texture of the frame was drawn at, screenGeneration the count of
    // size changes that size is from.
    public void Publish(uint frameId, int sceneEntry, bool sceneTransparentDrawn, uint width, uint height,
                        ushort screenGeneration, FrameLayerList layers)
    {
        if (!_channel.IsOpen) return;

        int at = OffsetRecords + (int)(_writeCount % RecordCapacity) * RecordStride;

        _channel.WriteUInt32(at + OffsetFrameId, frameId);
        _channel.WriteByte(at + OffsetCount, (byte)layers.Count);
        _channel.WriteByte(at + OffsetSceneEntry, (byte)(sbyte)sceneEntry);
        _channel.WriteByte(at + OffsetSceneTransparent, sceneTransparentDrawn ? (byte)1 : (byte)0);
        _channel.WriteUInt32(at + OffsetSession, FfxSession.Id);
        _channel.WriteUInt16(at + OffsetWidth, (ushort)width);
        _channel.WriteUInt16(at + OffsetHeight, (ushort)height);
        _channel.WriteUInt16(at + OffsetScreenGen, screenGeneration);

        for (int index = 0; index < layers.Count; index++)
        {
            ref readonly FrameLayer layer = ref layers[index];
            int layerAt = at + OffsetLayers + index * LayerStride;

            _channel.WriteByte  (layerAt + 0,  (byte)layer.Kind);
            _channel.WriteByte  (layerAt + 1,  (byte)layer.Texture);
            _channel.WriteByte  (layerAt + 2,  (byte)layer.Colour.Blend);
            _channel.WriteByte  (layerAt + 3,  (byte)layer.Source);
            _channel.WriteSingle(layerAt + 4,  layer.Colour.R);
            _channel.WriteSingle(layerAt + 8,  layer.Colour.G);
            _channel.WriteSingle(layerAt + 12, layer.Colour.B);
            _channel.WriteSingle(layerAt + 16, layer.Colour.A);
            _channel.WriteByte  (layerAt + 20, (byte)layer.Destination);
            _channel.WriteByte  (layerAt + 21, layer.Run);
            _channel.WriteSingle(layerAt + 24, layer.Sampling.ScaleX);
            _channel.WriteSingle(layerAt + 28, layer.Sampling.ScaleY);
            _channel.WriteSingle(layerAt + 32, layer.Sampling.BiasX);
            _channel.WriteSingle(layerAt + 36, layer.Sampling.BiasY);
            _channel.WriteSingle(layerAt + 40, layer.Sampling.AlphaFloor);
        }

        // Bot: UE5 trusts a record only while WriteCount shows it fully written and not yet being overwritten.
        Thread.MemoryBarrier();
        _channel.WriteUInt32(OffsetWriteCount, ++_writeCount);
    }
}
