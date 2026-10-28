using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

public sealed record FfxStart(bool AlreadyRunning, int Pid, double BootSeconds, bool Debugger);

// Bot: Starts and stops the FFX the harness owns, through Fahrenheit's stage0 as launch_fh.bat does. It never stops a
// game it didn't start. Ready means the mod's game harness is ticking in a new session. Stage0's debugger stalls scene
// loads, so it is attached only when asked for, to catch a crash in a core dump.
internal sealed class FfxLauncher(HarnessPaths paths, HarnessOwnership ownership, OwnedProcessStopper stopper, GameHarnessClient driver, DaemonLog log)
{
    private static readonly TimeSpan ProcessTimeout = TimeSpan.FromSeconds(60);
    private static readonly TimeSpan ReadyTimeout   = TimeSpan.FromSeconds(180);
    private static readonly TimeSpan StopTimeout    = TimeSpan.FromSeconds(30);
    private static readonly TimeSpan BootPoll       = TimeSpan.FromMilliseconds(250);

    public async Task<FfxStart> StartAsync(bool debugger, CancellationToken ct)
    {
        IReadOnlyList<int> owned = ownership.OwnedPids("FFX");
        if (owned.Count > 0)
        {
            bool running = ownership.FfxDebugger;
            if (debugger != running)
                throw new HarnessException($"the harness's FFX (pid {owned[0]}) runs {(running ? "with" : "without")} the debugger; stop_ffx first to switch");
            await driver.RequireTickingAsync(ct);
            return new FfxStart(true, owned[0], 0, running);
        }

        IReadOnlyList<int> lent = ownership.LentPids("FFX");
        if (lent.Count > 0) throw new HarnessException($"the user's lent FFX (pid {lent[0]}) is running; drive it, no start_ffx needed");

        DesktopSession.Require("FFX");
        var clock = Stopwatch.StartNew();
        uint previousSession = driver.Session;
        var before = Process.GetProcessesByName("FFX").Select(p => p.Id).ToHashSet();

        string stage0 = Path.Combine(paths.FahrenheitBin, "fhstage0.exe");
        if (!File.Exists(stage0)) throw new HarnessException($"no {stage0}; build fahrenheit-src first");

        string arguments = debugger ? @"..\..\FFX.exe" : @"..\..\FFX.exe --extdbg";
        Process launcher = Process.Start(new ProcessStartInfo(stage0, arguments)
        {
            WorkingDirectory = paths.FahrenheitBin,
            UseShellExecute  = true,
        }) ?? throw new HarnessException("fhstage0 didn't start");
        ownership.Adopt(launcher);
        ownership.FfxDebugger = debugger;
        log.Info($"started fhstage0 pid {launcher.Id}, debugger {(debugger ? "on" : "off")}");

        // Bot: Not cancellable: an unadopted game would read as the user's.
        Process game = await WaitForNewGameAsync(before);
        ownership.Adopt(game);
        log.Info($"FFX pid {game.Id} is the harness's");

        while (driver.Session == previousSession || !await driver.IsTickingAsync(TimeSpan.FromSeconds(1), ct))
        {
            if (game.HasExited) throw new HarnessException("FFX exited during boot; see the newest fahrenheit/logs folder");
            if (clock.Elapsed > ReadyTimeout) throw new HarnessException($"FFX started but its game harness didn't tick within {ReadyTimeout.TotalSeconds:0}s; is the current mod deployed?");
            await Task.Delay(BootPoll, ct);
        }

        return new FfxStart(false, game.Id, Math.Round(clock.Elapsed.TotalSeconds, 1), debugger);
    }

    public IReadOnlyList<int> Stop()
    {
        var stopped = new List<int>();
        foreach (string name in new[] { "FFX", "fhstage0" })
        {
            IReadOnlyList<int> killed = stopper.Stop(name, StopTimeout);
            if (killed.Count > 0) log.Info($"stopped {name} pid {string.Join(", ", killed)}");
            stopped.AddRange(killed);
        }
        return stopped;
    }

    private static async Task<Process> WaitForNewGameAsync(HashSet<int> before)
    {
        var clock = Stopwatch.StartNew();
        while (clock.Elapsed < ProcessTimeout)
        {
            Process? game = Process.GetProcessesByName("FFX").FirstOrDefault(p => !before.Contains(p.Id));
            if (game != null) return game;
            await Task.Delay(250);
        }
        throw new HarnessException($"no new FFX process within {ProcessTimeout.TotalSeconds:0}s of starting fhstage0");
    }
}
