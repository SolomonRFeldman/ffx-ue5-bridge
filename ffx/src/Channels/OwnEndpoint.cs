using System;
using System.IO.MemoryMappedFiles;
using System.Threading;

using Fahrenheit;

using static FfxUe5.ChannelLayout;

namespace FfxUe5;

// Bot: FFX's side of the channels, open for as long as FFX runs.
internal sealed class OwnEndpoint
{
    private readonly SharedMemoryChannel _section = new();
    private uint _revision;
    private uint _send;

    public uint Session { get; } = (uint)Random.Shared.NextInt64(1, 1L << 32);

    public OwnEndpoint(FhLogger logger)
    {
        _section.Open(FfxEndpointName, EndpointSize, MemoryMappedFileAccess.ReadWrite, logger);
        _section.WriteUInt32(OffEndpointSession, 0);
        _section.WriteUInt32(OffEndpointVersion, ChannelLayout.Version);
        _section.WriteUInt32(OffEndpointProcess, (uint)Environment.ProcessId);
        _section.WriteUInt32(OffEndpointRevision, 0);
        _section.WriteUInt32(OffEndpointSend, 0);
        Thread.MemoryBarrier();
        _section.WriteUInt32(OffEndpointSession, Session);
    }

    public void AnnounceChannel()
    {
        Thread.MemoryBarrier();
        _section.WriteUInt32(OffEndpointRevision, ++_revision);
    }

    // Bot: The number of the send that begins.
    public uint BeginSend()
    {
        _section.WriteUInt32(OffEndpointSend, ++_send);
        return _send;
    }
}
