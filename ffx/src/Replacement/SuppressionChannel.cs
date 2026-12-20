using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

internal sealed record SuppressionSnapshot(
    List<(string Cluster, string Shape)> Shapes,
    Dictionary<string, List<int>> FieldEffectEntriesByLevel,
    List<int> SpellMagicIds,
    List<int> BattleEffectKeys);

// Bot: Reads the UE5-published suppression snapshot: seqlock version (odd while writing), shape entry
// count, then u16-length-prefixed UTF-8 (cluster path, shape name) pairs; then the field effect room count and per
// room a u16-length-prefixed UTF-8 level name, a u16 entry count and that many u16 fp entry indices; then the spell count and that many i32 magic ids; then
// the battle effect count and that many i32 packed battle effect rule keys (BattleEffectKey: source << 16 | role << 12 |
// effNo). A read that races a write is discarded and retried next tick.
internal sealed class SuppressionChannel
{
    public const string MmfName = "FFX_UE5_Suppression";
    public const int    MmfSize = 256 * 1024;

    private const int OffVersion = 0;
    private const int OffCount   = 4;
    private const int OffEntries = 8;

    private readonly SharedMemoryChannel _channel = new();

    private uint _appliedVersion;

    public void Open(FhLogger logger) => _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);

    public bool TryReadSnapshot(out SuppressionSnapshot snapshot)
    {
        snapshot = new SuppressionSnapshot(new List<(string, string)>(), new Dictionary<string, List<int>>(), new List<int>(), new List<int>());
        if (!_channel.IsOpen) return false;

        uint before = _channel.ReadUInt32(OffVersion);
        if (before == _appliedVersion || (before & 1) != 0) return false;

        int offset = OffEntries;
        if (!TryReadShapes(ref offset, snapshot.Shapes)) return false;
        if (!TryReadFieldEffectEntries(ref offset, snapshot.FieldEffectEntriesByLevel)) return false;
        if (!TryReadIds(ref offset, snapshot.SpellMagicIds)) return false;
        if (!TryReadIds(ref offset, snapshot.BattleEffectKeys)) return false;

        if (_channel.ReadUInt32(OffVersion) != before) return false;

        _appliedVersion = before;
        return true;
    }

    private bool TryReadShapes(ref int offset, List<(string Cluster, string Shape)> shapes)
    {
        int count = (int)_channel.ReadUInt32(OffCount);
        for (int i = 0; i < count; i++)
        {
            if (offset + 4 > MmfSize) return false;

            int clusterLength = _channel.ReadUInt16(offset);
            int shapeLength   = _channel.ReadUInt16(offset + 2);
            if (offset + 4 + clusterLength + shapeLength > MmfSize) return false;

            byte[] text = new byte[clusterLength + shapeLength];
            _channel.ReadBytes(offset + 4, text, text.Length);

            shapes.Add((
                Encoding.UTF8.GetString(text, 0, clusterLength),
                Encoding.UTF8.GetString(text, clusterLength, shapeLength)));

            offset += 4 + clusterLength + shapeLength;
        }
        return true;
    }

    private bool TryReadFieldEffectEntries(ref int offset, Dictionary<string, List<int>> entriesByLevel)
    {
        if (offset + 4 > MmfSize) return false;

        int roomCount = (int)_channel.ReadUInt32(offset);
        offset += 4;
        if (roomCount < 0 || roomCount > (MmfSize - offset) / 4) return false;

        for (int room = 0; room < roomCount; room++)
        {
            if (offset + 2 > MmfSize) return false;
            int levelLength = _channel.ReadUInt16(offset);
            if (offset + 2 + levelLength + 2 > MmfSize) return false;

            byte[] level = new byte[levelLength];
            _channel.ReadBytes(offset + 2, level, levelLength);
            offset += 2 + levelLength;

            int entryCount = _channel.ReadUInt16(offset);
            offset += 2;
            if (offset + entryCount * 2 > MmfSize) return false;

            byte[] entryBytes = new byte[entryCount * 2];
            _channel.ReadBytes(offset, entryBytes, entryBytes.Length);
            offset += entryBytes.Length;

            var entries = new List<int>(entryCount);
            for (int i = 0; i < entryCount; i++) entries.Add(BitConverter.ToUInt16(entryBytes, i * 2));
            entriesByLevel[Encoding.UTF8.GetString(level)] = entries;
        }
        return true;
    }

    private bool TryReadIds(ref int offset, List<int> ids)
    {
        if (offset + 4 > MmfSize) return false;

        int count = (int)_channel.ReadUInt32(offset);
        offset += 4;
        if (count < 0 || count > (MmfSize - offset) / 4) return false;

        byte[] bytes = new byte[count * 4];
        _channel.ReadBytes(offset, bytes, bytes.Length);
        for (int i = 0; i < count; i++) ids.Add(BitConverter.ToInt32(bytes, i * 4));
        offset += bytes.Length;
        return true;
    }
}
