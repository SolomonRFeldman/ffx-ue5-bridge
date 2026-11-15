using System;
using System.IO.MemoryMappedFiles;
using System.Numerics;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes every fp entry of the loaded room once per game update, replaced or not, read by the
// plugin's FFXFieldEffectInstanceChannel. Sequence-locked: the sequence is odd while a write is in
// progress. Header: sequence u32, layout version u32, instance count u32, level name length u16, then
// the level name (UTF-8) at OffLevelName. Per instance (InstanceStride bytes from OffInstances): entry
// index u16, run state u8, has-matrix u8, pad u32, then FFX's row-vector world matrix
// (16 x f32, FFX world units, y down), meaningful only with has-matrix set.
internal sealed class FieldEffectInstanceChannel
{
    public const string MmfName = "FFX_UE5_FieldEffects";
    public const int    MmfSize = OffInstances + MaxInstances * InstanceStride;

    private const uint LayoutVersion   = 2;
    private const int  OffSequence     = 0;
    private const int  OffLayout       = 4;
    private const int  OffCount        = 8;
    private const int  OffLevelLength  = 12;
    private const int  OffLevelName    = 16;
    private const int  MaxLevelName    = 48;
    private const int  OffInstances    = 64;
    private const int  InstanceStride  = 72;
    private const int  MaxInstances    = FieldEffectPlacement.Capacity;

    private readonly SharedMemoryChannel _channel = new();
    private readonly FhLogger _logger;

    private uint _sequence;
    private bool _publishedEmpty;

    public FieldEffectInstanceChannel(FhLogger logger)
    {
        _logger = logger;
    }

    public void Open()
    {
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, _logger);
        _channel.WriteUInt32(OffLayout, LayoutVersion);
    }

    // Bot: Game thread. A room with no entries is published once, then costs no work per frame.
    public void Publish(string level, int entryCount, FieldEffectPlacement placement)
    {
        if (!_channel.IsOpen) return;
        if (entryCount == 0)
        {
            if (_publishedEmpty) return;
            _publishedEmpty = true;
        }
        else
        {
            _publishedEmpty = false;
        }

        _channel.WriteUInt32(OffSequence, ++_sequence);

        byte[] levelBytes = Encoding.UTF8.GetBytes(level);
        int levelLength = Math.Min(levelBytes.Length, MaxLevelName);
        _channel.WriteUInt16(OffLevelLength, (ushort)levelLength);
        if (levelLength > 0) _channel.WriteBytes(OffLevelName, levelBytes, levelLength);

        for (int entry = 0; entry < entryCount; entry++)
        {
            int at = OffInstances + entry * InstanceStride;
            bool hasMatrix = placement.TryGetMatrix(entry, out Matrix4x4 matrix);

            _channel.WriteUInt16(at + 0, (ushort)entry);
            _channel.WriteByte  (at + 2, (byte)FieldEffectPlacement.ReadRunState(entry));
            _channel.WriteByte  (at + 3, hasMatrix ? (byte)1 : (byte)0);
            if (hasMatrix) _channel.WriteStruct(at + 8, ref matrix);
        }

        _channel.WriteUInt32(OffCount, (uint)entryCount);
        _channel.WriteUInt32(OffSequence, ++_sequence);
    }
}
