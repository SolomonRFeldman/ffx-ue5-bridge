using System;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Watches the build-id that build.ps1 writes beside the daemon's exe. When a new harness build lands it asks for a
// restart, and once no call runs and no recording waits to be collected, it says the daemon may go.
internal sealed class BuildWatcher(DaemonRestart restart, RecordingService recorder, DaemonLog log)
{
    public const string BuildIdFile = "build-id";

    private static readonly TimeSpan CheckEvery = TimeSpan.FromSeconds(1);

    private readonly string? _running = Read();

    public string? RunningBuild => _running;

    // Bot: Completes when the daemon should restart; never, until ct, when no new build lands.
    public async Task WaitForRestartAsync(CancellationToken ct)
    {
        using var timer = new PeriodicTimer(CheckEvery);
        while (await timer.WaitForNextTickAsync(ct))
        {
            if (Read() is { } landed && landed != _running && restart.Request($"harness build {landed} landed"))
                log.Info($"harness build {landed} landed; restarting onto it once no call runs and no recording waits to be collected");
            if (restart.Pending && restart.Idle && !recorder.HoldsRecording) return;
        }
    }

    private static string? Read()
    {
        try
        {
            return File.ReadAllText(Path.Combine(AppContext.BaseDirectory, BuildIdFile)).Trim();
        }
        catch (FileNotFoundException)
        {
            return null;
        }
    }
}
