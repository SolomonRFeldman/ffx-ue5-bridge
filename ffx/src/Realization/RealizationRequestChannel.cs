using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: The models UE5 realizes, as the plugin's FFXRealizationRequestChannel.h publishes them: seqlock version (odd
// while writing), u32 model count, then that many u16 model ids.
internal sealed class RealizationRequestChannel
{
    public const string MmfName = "FFX_UE5_RealizationRequests";

    private const int OffVersion = 0;
    private const int OffCount   = 4;
    private const int OffIds     = 8;
    private const int MaxModels  = 1024;
    private const int MmfSize    = OffIds + MaxModels * sizeof(ushort);

    private readonly SharedMemoryChannel _channel = new();
    private readonly HashSet<ushort>     _requested = new();
    private readonly List<ushort>        _reading = new();

    private uint _appliedVersion;

    public IReadOnlySet<ushort> Requested => _requested;

    public void Open(FhLogger logger) => _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.Read, logger);

    // Bot: Game thread. Keeps the last whole list while the plugin is mid-write.
    public void Refresh()
    {
        if (!_channel.IsOpen) return;

        uint before = _channel.ReadUInt32(OffVersion);
        if (before == _appliedVersion || (before & 1) != 0) return;

        int count = Math.Min((int)_channel.ReadUInt32(OffCount), MaxModels);
        _reading.Clear();
        for (int index = 0; index < count; index++) _reading.Add(_channel.ReadUInt16(OffIds + index * sizeof(ushort)));

        if (_channel.ReadUInt32(OffVersion) != before) return;
        _appliedVersion = before;

        _requested.Clear();
        _requested.UnionWith(_reading);
    }
}
