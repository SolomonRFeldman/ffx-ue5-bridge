using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes every filter slot's state once per frame, stamped with the frameId the mirror
// stamps its pixels with, so UE5 can apply a filter to the frame it belongs to.
internal sealed class ScreenFilterStateChannel
{
    public const string MmfName = "FFX_UE5_ScreenFilterState";
    public const int    MmfSize = 2048;

    private const int  OffsetWriteCount = 0;
    private const int  OffsetRecords    = 16;
    private const int  RecordStride     = 96;
    private const uint RecordCapacity   = 16;

    private const int SlotStride       = 16;
    private const int OffsetComposited = 84;

    private readonly SharedMemoryChannel _channel = new();

    private uint _writeCount;
    private bool _composited_this_frame;
    public void NoteBlendFrameDraw() => _composited_this_frame = true;

    public void Open(FhLogger logger) =>
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);

    public void Publish(uint frameId)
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

        _channel.WriteByte(at + OffsetComposited, _composited_this_frame ? (byte)1 : (byte)0);
        _composited_this_frame = false;

        _channel.WriteUInt32(OffsetWriteCount, ++_writeCount);
    }
}
