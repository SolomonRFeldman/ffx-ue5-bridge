using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Numerics;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes the loaded room's replaced field effect entries once per game update, read by the
// plugin's FFXFieldEffectInstanceChannel. Sequence-locked: the sequence is odd while a write is in
// progress. Header: sequence u32, layout version u32, instance count u32, level name length u16, then
// the level name (UTF-8) at OffLevelName. Per instance (InstanceStride bytes from OffInstances): entry
// index u16, run state u8, has-matrix u8, pad u32, definition u64, then FFX's row-vector world matrix
// (16 x f32, FFX world units, y down), meaningful only with has-matrix set.
internal sealed class FieldEffectInstanceChannel
{
    public const string MmfName = "FFX_UE5_FieldEffects";
    public const int    MmfSize = OffInstances + MaxInstances * InstanceStride;

    private const uint LayoutVersion   = 1;
    private const int  OffSequence     = 0;
    private const int  OffLayout       = 4;
    private const int  OffCount        = 8;
    private const int  OffLevelLength  = 12;
    private const int  OffLevelName    = 16;
    private const int  MaxLevelName    = 48;
    private const int  OffInstances    = 64;
    private const int  InstanceStride  = 80;
    private const int  MaxInstances    = 128; // Bot: FpPart's capacity, so every room's entries fit.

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

    // Bot: Game thread. With nothing replaced, one empty publish and then no work per frame.
    public void Publish(string level, IReadOnlyDictionary<int, ulong> definitionByEntry, FieldEffectPlacement placement)
    {
        if (!_channel.IsOpen) return;
        if (definitionByEntry.Count == 0)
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

        int count = 0;
        foreach ((int entry, ulong entryDefinition) in definitionByEntry)
        {
            int at = OffInstances + count * InstanceStride;
            bool hasMatrix = placement.TryGetMatrix(entry, out Matrix4x4 matrix);
            ulong definition = entryDefinition;

            _channel.WriteUInt16(at + 0, (ushort)entry);
            _channel.WriteByte  (at + 2, (byte)FieldEffectPlacement.ReadRunState(entry));
            _channel.WriteByte  (at + 3, hasMatrix ? (byte)1 : (byte)0);
            _channel.WriteStruct(at + 8, ref definition);
            if (hasMatrix) _channel.WriteStruct(at + 16, ref matrix);
            count++;
        }

        _channel.WriteUInt32(OffCount, (uint)count);
        _channel.WriteUInt32(OffSequence, ++_sequence);
    }
}
