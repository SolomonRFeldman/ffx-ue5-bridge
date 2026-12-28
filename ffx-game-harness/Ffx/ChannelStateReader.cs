using System;
using System.Diagnostics;
using System.IO.MemoryMappedFiles;

using FfxUe5;

namespace FfxGameHarness;

internal sealed class FfxGoneException(string message) : HarnessException(message);

// Bot: Reads a state FFX sends UE5 over the mod's channels, as what the harness makes of it. Safe to share between threads.
internal sealed class ChannelStateReader<TSent, T>(string channel, string description, Func<TSent, T> view) where TSent : struct where T : class
{
    private const int CopyAttempts = 100;

    private readonly object _lock = new();

    private uint                   _session;
    private ChannelSectionReader?  _section;
    private Func<ValueReader, TSent>? _decode;
    private T?                     _latest;
    private string                 _key = "";

    // Bot: Null while FFX has none.
    public T? TryGet() => TryGetKeyed()?.Value;

    // Bot: With a key naming what was sent.
    public (string Key, T Value)? TryGetKeyed()
    {
        lock (_lock)
        {
            Follow(RunningSession());
            Refresh();
            return _latest is null ? null : (_key, _latest);
        }
    }

    // Bot: A game's shared memory outlives it while another program holds it open.
    private static uint RunningSession()
    {
        using MemoryMappedViewAccessor endpoint = FfxUe5.GenerationalSectionReader.OpenExisting(ChannelLayout.FfxEndpointName, ChannelLayout.EndpointSize)
            ?? throw new FfxGoneException("FFX isn't running, or its mod predates the channels");

        uint session = endpoint.ReadUInt32(ChannelLayout.OffEndpointSession);
        if (session == 0 || !IsRunning((int)endpoint.ReadUInt32(ChannelLayout.OffEndpointProcess))) throw new FfxGoneException("FFX has exited");

        uint version = endpoint.ReadUInt32(ChannelLayout.OffEndpointVersion);
        if (version == ChannelLayout.Version) return session;
        throw new HarnessException($"FFX's mod has channel layout v{version}, the harness reads v{ChannelLayout.Version}: merge main into the checkout FFX's mod was built in and rebuild it");
    }

    private static bool IsRunning(int processId)
    {
        try
        {
            using Process process = Process.GetProcessById(processId);
            return !process.HasExited;
        }
        catch (ArgumentException) { return false; }
    }

    private void Follow(uint session)
    {
        if (session == _session) return;

        _section?.Close();
        _section = new ChannelSectionReader(session, channel);
        _session = session;
        _decode  = null;
        _latest  = null;
    }

    private void Refresh()
    {
        if (!_section!.Refresh())
            throw new HarnessException($"FFX sends no {description}: it is still starting, or its mod predates the {channel} channel");

        _decode ??= ValueDecoder.For<TSent>(ValueShape.Read(new ValueReader(_section.Shape)));

        // Bot: Failing to copy it looks like nothing new was sent, so a first value being written is tried again.
        for (int attempt = 0; attempt < CopyAttempts; attempt++)
        {
            if (_section.TryRead(out SentValue sent))
            {
                _latest = sent.Bytes is null ? null : view(_decode(new ValueReader(sent.Bytes)));
                _key    = $"{_session}_{sent.Sequence}";
                _section.MarkTaken(sent);
                return;
            }
            if (_latest is not null) return;
        }
    }
}
