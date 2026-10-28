using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Ue5Traced is false unless UE5 traced the run and confirmed closing the trace; Failure is why recording FFX stopped early.
public sealed record RecordingSummary(string Directory, int FfxTicks, bool Ue5Traced, string? Failure);

// Bot: Records both sides of a run into one directory: FFX's snapshot per tick (ffx-ticks.jsonl), and the
// plugin's trace (ue5.jsonl) when a play session answers.
internal sealed class SessionRecorder(GameHarnessClient driver, GameHarnessTraceClient trace)
{
    public const string TicksFile = "ffx-ticks.jsonl";
    public const string Ue5File   = "ue5.jsonl";

    // Bot: Trace requests aren't cancellable, so UE5 is never left tracing with no recording to stop it.
    public async Task<ActiveRecording> StartAsync(string directory)
    {
        Directory.CreateDirectory(directory);
        bool traced = await trace.StartAsync(Path.Combine(directory, Ue5File), CancellationToken.None);
        return new ActiveRecording(directory, driver, trace, traced);
    }
}

internal sealed class ActiveRecording
{
    private static readonly TimeSpan PollInterval = TimeSpan.FromMilliseconds(4);

    private readonly string                  _directory;
    private readonly GameHarnessTraceClient  _trace;
    private readonly bool                    _ue5Traced;
    private readonly CancellationTokenSource _stop = new();
    private readonly Task                    _loop;

    private int _ffxTicks;

    public ActiveRecording(string directory, GameHarnessClient driver, GameHarnessTraceClient trace, bool ue5Traced)
    {
        _directory = directory;
        _trace     = trace;
        _ue5Traced = ue5Traced;
        _loop      = Task.Run(() => RecordAsync(driver, _stop.Token));
    }

    public async Task<RecordingSummary> StopAsync()
    {
        await _stop.CancelAsync();
        string? failure = null;
        try
        {
            await _loop;
        }
        catch (HarnessException ex)
        {
            failure = ex.Message;
        }
        bool ue5Closed = _ue5Traced && await _trace.StopAsync(CancellationToken.None);
        return new RecordingSummary(_directory, _ffxTicks, ue5Closed, failure);
    }

    private async Task RecordAsync(GameHarnessClient driver, CancellationToken ct)
    {
        using var ticks = new StreamWriter(Path.Combine(_directory, SessionRecorder.TicksFile));

        uint lastTick = driver.Tick;

        while (!ct.IsCancellationRequested)
        {
            FfxSnapshot snapshot = driver.Read();
            if (snapshot.Tick != lastTick)
            {
                lastTick = snapshot.Tick;
                ticks.WriteLine(JsonSerializer.Serialize(snapshot, HarnessProtocol.Json));
                _ffxTicks++;
            }

            try { await Task.Delay(PollInterval, ct); }
            catch (OperationCanceledException) { }
        }
    }
}
