using System;
using System.Diagnostics;
using System.IO.MemoryMappedFiles;
using System.Text;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Starts and stops the plugin's trace (FFXGameHarnessTraceChannel.h). The harness writes the output path, empty to stop,
// then bumps RequestSeq; a running play session answers with AckResult, then AckSeq = RequestSeq, at its next frame.
internal sealed class GameHarnessTraceClient : IDisposable
{
    private const string Name = "FFX_UE5_GameHarnessTrace";
    private const int    Size = 1024;

    private const int OffRequestSeq = 0;
    private const int OffAckSeq     = 4;
    private const int OffAckResult  = 8;
    private const int OffPathLength = 12;
    private const int OffPath       = 16;

    private static readonly TimeSpan AckTimeout = TimeSpan.FromSeconds(3);

    private readonly MemoryMappedFile         _mmf  = MemoryMappedFile.CreateOrOpen(Name, Size);
    private readonly MemoryMappedViewAccessor _view;

    public GameHarnessTraceClient() => _view = _mmf.CreateViewAccessor(0, Size);

    // Bot: False when no UE5 play session answered.
    public Task<bool> StartAsync(string path, CancellationToken ct) => RequestAsync(path, ct);

    public Task<bool> StopAsync(CancellationToken ct) => RequestAsync("", ct);

    // Bot: Whether a UE5 play world is running the plugin: a stop request is harmless and answered by one.
    public Task<bool> IsPlayingAsync(CancellationToken ct) => RequestAsync("", ct);

    private async Task<bool> RequestAsync(string path, CancellationToken ct)
    {
        byte[] utf8 = Encoding.UTF8.GetBytes(path);
        if (utf8.Length > Size - OffPath) throw new HarnessException($"trace path is longer than {Size - OffPath} bytes: {path}");

        uint seq = WriteRequest(utf8);

        var clock = Stopwatch.StartNew();
        while (clock.Elapsed < AckTimeout)
        {
            if (_view.ReadUInt32(OffAckSeq) == seq) return Succeeded(path);
            await Task.Delay(10, ct);
        }

        // Bot: UE5 acts on the newest request at its next frame, so a stop in place of the unanswered one keeps a late
        // frame from leaving a trace running.
        WriteRequest([]);
        return false;
    }

    private uint WriteRequest(byte[] utf8)
    {
        _view.WriteArray(OffPath, utf8, 0, utf8.Length);
        _view.Write(OffPathLength, (ushort)utf8.Length);
        uint seq = _view.ReadUInt32(OffRequestSeq) + 1;
        Thread.MemoryBarrier();
        _view.Write(OffRequestSeq, seq);
        return seq;
    }

    private bool Succeeded(string path)
    {
        if (_view.ReadUInt32(OffAckResult) == 0)
            throw new HarnessException($"the UE5 play session couldn't open its trace file {path}; see the editor's log");
        return true;
    }

    public void Dispose()
    {
        _view.Dispose();
        _mmf.Dispose();
    }
}
