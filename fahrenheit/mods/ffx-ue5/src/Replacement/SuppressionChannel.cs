using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Reads the UE5-published suppression snapshot: seqlock version (odd while writing), entry
// count, then u16-length-prefixed UTF-8 (cluster path, shape name) pairs. A read that races a
// write is discarded and retried next tick.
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

    public bool TryReadSnapshot(out List<(string Cluster, string Shape)> entries)
    {
        entries = new List<(string, string)>();
        if (!_channel.IsOpen) return false;

        uint before = _channel.ReadUInt32(OffVersion);
        if (before == _appliedVersion || (before & 1) != 0) return false;

        int count  = (int)_channel.ReadUInt32(OffCount);
        int offset = OffEntries;

        for (int i = 0; i < count; i++)
        {
            if (offset + 4 > MmfSize) return false;

            int clusterLength = _channel.ReadUInt16(offset);
            int shapeLength   = _channel.ReadUInt16(offset + 2);
            if (offset + 4 + clusterLength + shapeLength > MmfSize) return false;

            byte[] text = new byte[clusterLength + shapeLength];
            _channel.ReadBytes(offset + 4, text, text.Length);

            entries.Add((
                Encoding.UTF8.GetString(text, 0, clusterLength),
                Encoding.UTF8.GetString(text, clusterLength, shapeLength)));

            offset += 4 + clusterLength + shapeLength;
        }

        if (_channel.ReadUInt32(OffVersion) != before) return false;

        _appliedVersion = before;
        return true;
    }
}
