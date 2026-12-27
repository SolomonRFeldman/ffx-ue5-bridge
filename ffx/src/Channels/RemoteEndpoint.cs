using System;
using System.Diagnostics;
using System.IO.MemoryMappedFiles;

using Fahrenheit;

using static FfxUe5.ChannelLayout;

namespace FfxUe5;

// Bot: UE5's side of the channels: one session for each game played in it, over once its process is gone.
internal sealed class RemoteEndpoint
{
    private readonly FhLogger _logger;
    private readonly SharedMemoryChannel _section = new();
    private Process? _process;
    private uint _endedSession;

    // Bot: 0 while no UE5 plays.
    public uint Session { get; private set; }

    // Bot: Goes up with each channel UE5 opens.
    public uint Revision => _section.ReadUInt32(OffEndpointRevision);

    // Bot: The number of its last send as FFX's step began.
    public uint LastSend { get; private set; }

    // Bot: Before its first send, as while it loads, it misses what is sent, and what the step FFX is in by then sends too.
    public bool IsInStep => Session != 0 && LastSend != 0;

    public RemoteEndpoint(FhLogger logger)
    {
        _logger = logger;
        _section.Open(Ue5EndpointName, EndpointSize, MemoryMappedFileAccess.ReadWrite, logger);
    }

    public void Follow()
    {
        uint now = ReadSession();
        LastSend = now == 0 ? 0 : _section.ReadUInt32(OffEndpointSend);
        if (now == Session) return;

        if (now == 0) _endedSession = Session;
        Session = now;
    }

    private uint ReadSession()
    {
        uint written = _section.ReadUInt32(OffEndpointSession);
        if (written == 0 || written == _endedSession) return 0;
        if (written == Session) return _process!.HasExited ? 0 : written;

        uint version = _section.ReadUInt32(OffEndpointVersion);
        if (version != ChannelLayout.Version) _logger.Error($"[channels] UE5 has channel layout {version} and FFX's mod {ChannelLayout.Version}; build both from one checkout");
        else if (TryOpenProcess((int)_section.ReadUInt32(OffEndpointProcess))) return written;

        _endedSession = written;
        return 0;
    }

    private bool TryOpenProcess(int id)
    {
        _process?.Dispose();
        try { _process = Process.GetProcessById(id); }
        catch (ArgumentException) { _process = null; }
        return _process is not null;
    }
}
