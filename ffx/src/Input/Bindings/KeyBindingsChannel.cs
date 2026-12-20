using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Text;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

/// <summary>
///     Bot: FFX's key bindings shared with UE5 (FFXKeyBindingsChannel.h): FFX publishes its rows with their slots and
///     defaults; UE5 writes the bindings its settings hold where they differ from FFX's defaults, then bumps their
///     version (0 until UE5 first writes). Rows are written under a seqlock: an odd Published means a write is under way.
/// </summary>
internal sealed class KeyBindingsChannel
{
    public readonly record struct Binding(int Slot, int Code);

    private const string MmfName = "FFX_UE5_KeyBindings";
    private const int    MmfSize = 8192;

    private const int OffsetPublished       = 0;
    private const int OffsetRowCount        = 4;
    private const int OffsetBindingsVersion = 8;
    private const int OffsetBindingCount    = 12;
    private const int OffsetBindings        = 16;
    private const int MaxBindings           = 64;
    private const int BindingSize           = 8;

    private const int OffsetRows = 576;
    private const int RowSize    = 128;
    private const int MaxRows    = (MmfSize - OffsetRows) / RowSize;

    private const int RowDevice   = 0;
    private const int RowSlots    = 4;
    private const int RowDefaults = 12;
    private const int RowLabel    = 20;
    private const int LabelSize   = RowSize - RowLabel;

    private readonly SharedMemoryChannel _channel = new();
    private uint _published;

    public void Open(FhLogger logger) => _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);

    public bool IsOpen => _channel.IsOpen;

    public void Publish(IReadOnlyList<FfxBindingRow> rows, FhLogger logger)
    {
        if (rows.Count > MaxRows)
        {
            logger.Error($"[key-bindings] FFX has {rows.Count} binding rows; UE5's channel holds {MaxRows}. None were published.");
            return;
        }

        _channel.WriteUInt32(OffsetPublished, ++_published);
        _channel.WriteUInt32(OffsetRowCount, (uint)rows.Count);
        for (int i = 0; i < rows.Count; i++)
        {
            FfxBindingRow row = rows[i];
            int at = OffsetRows + i * RowSize;
            _channel.WriteByte(at + RowDevice, (byte)row.Device);
            WriteSlot(at, 0, row.Slot);
            WriteSlot(at, 1, row.SecondSlot);

            byte[] label = new byte[LabelSize];
            byte[] text  = Encoding.UTF8.GetBytes(row.Label);
            Array.Copy(text, label, Math.Min(text.Length, LabelSize - 1));
            _channel.WriteBytes(at + RowLabel, label, LabelSize);
        }
        _channel.WriteUInt32(OffsetPublished, ++_published);
    }

    // Bot: False when UE5 hasn't written since appliedVersion, or is writing now.
    public bool TryReadBindings(uint appliedVersion, out uint version, out List<Binding> bindings)
    {
        bindings = [];
        version  = _channel.ReadUInt32(OffsetBindingsVersion);
        if (version == 0 || version == appliedVersion) return false;
        Interlocked.MemoryBarrier();

        int count = (int)Math.Min(_channel.ReadUInt32(OffsetBindingCount), MaxBindings);
        for (int i = 0; i < count; i++)
        {
            int at = OffsetBindings + i * BindingSize;
            bindings.Add(new Binding((int)_channel.ReadUInt32(at), (int)_channel.ReadUInt32(at + 4)));
        }
        Interlocked.MemoryBarrier();
        return _channel.ReadUInt32(OffsetBindingsVersion) == version;
    }

    private void WriteSlot(int rowAt, int column, int slot)
    {
        bool shown = slot != FfxBindingRow.NoSlot;
        _channel.WriteUInt32(rowAt + RowSlots + column * 4, (uint)slot);
        _channel.WriteUInt32(rowAt + RowDefaults + column * 4, shown ? (uint)FfxKeyBindings.Default(slot) : 0);
    }
}
