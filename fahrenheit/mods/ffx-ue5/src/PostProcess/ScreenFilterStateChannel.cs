using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes every filter slot's state and the screen shaders that ran, once per frame, stamped
// with the frameId the mirror stamps its pixels with, so UE5 can apply a filter to the frame it
// belongs to.
internal sealed class ScreenFilterStateChannel
{
    public const string MmfName = "FFX_UE5_ScreenFilterState";
    public const int    MmfSize = 4096;

    private const int  OffsetWriteCount = 0;
    private const int  OffsetRecords    = 16;
    private const int  RecordStride     = 128;
    private const uint RecordCapacity   = 16;

    private const int SlotStride       = 16;
    private const int OffsetFilterDraws     = 84;
    private const int OffsetCoverColour      = 88;

    private readonly SharedMemoryChannel _channel = new();

    private uint _writeCount;

    public void Open(FhLogger logger) =>
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);

    public void Publish(uint frameId, in ScreenShaderFrame shaders)
    {
        if (!_channel.IsOpen) return;

        int at = OffsetRecords + (int)(_writeCount % RecordCapacity) * RecordStride;

        _channel.WriteUInt32(at, frameId);

        uint mask = ScreenFilterTable.ActiveMask;

        for (int slot = 0; slot < ScreenFilterTable.SlotCount; slot++)
        {
            ScreenFilterSlot current = ScreenFilterTable.Read(slot);

            bool is_running = ScreenFilterTable.IsActive(mask, slot) && current.FramesLeft > 0;
            int  slot_at    = at + 4 + slot * SlotStride;

            _channel.WriteByte (slot_at + 0, (byte)current.Mode);
            _channel.WriteByte (slot_at + 1, is_running ? (byte)1 : (byte)0);
            _channel.WriteByte (slot_at + 2, current.R);
            _channel.WriteByte (slot_at + 3, current.G);
            _channel.WriteByte (slot_at + 4, current.B);
            _channel.WriteInt16(slot_at + 6, current.Duration);
            _channel.WriteInt16(slot_at + 8,  current.FramesLeft);
            _channel.WriteInt16(slot_at + 10, current.Target);
            _channel.WriteInt16(slot_at + 12, current.Step);
        }

        _channel.WriteByte  (at + OffsetFilterDraws,     shaders.Draws);
        _channel.WriteSingle(at + OffsetCoverColour + 0,  shaders.CoverR);
        _channel.WriteSingle(at + OffsetCoverColour + 4,  shaders.CoverG);
        _channel.WriteSingle(at + OffsetCoverColour + 8,  shaders.CoverB);
        _channel.WriteSingle(at + OffsetCoverColour + 12, shaders.CoverA);

        _channel.WriteUInt32(OffsetWriteCount, ++_writeCount);
    }
}
