using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

public sealed record FfxStart(int Pid, bool AlreadyRunning, double BootSeconds, bool HeldAtBoot, RunnerBuild Build);

// Bot: Starts and stops the FFX the harness owns, through Fahrenheit's stage0 as launch-ffx.ps1 does, running the caller's
// checkout's mod, which it builds first, on the Fahrenheit release that checkout names; starting leaves the harness's FFX
// running when it already runs that build, else restarts it. It never stops a game it didn't start; stopping restores the
// auto saves state edits set aside (AutoSaveGuard also does once its FFX exits any other way). Ready means a new session
// of the mod's game harness either holds at its first frame (the display hidden) or ticks. A crash leaves stage0's dump
// in fahrenheit/crash. FFX's own display stays off, as it ships, unless asked for.
internal sealed class FfxLauncher(HarnessPaths paths, HarnessOwnership ownership, OwnedProcessStopper stopper, ModBuilder builder,
                                  FahrenheitInstaller fahrenheit, ModDeployer mod, AutoSaveGuard autoSave, GameHarnessClient driver,
                                  FrameGateClient frameGate, DaemonLog log)
{
    private static readonly TimeSpan ProcessTimeout = TimeSpan.FromSeconds(60);
    private static readonly TimeSpan ReadyTimeout   = TimeSpan.FromSeconds(180);
    private static readonly TimeSpan StopTimeout    = TimeSpan.FromSeconds(30);
    private static readonly TimeSpan BootPoll       = TimeSpan.FromMilliseconds(250);

    private const string NativeDisplayFlag = "FFX_UE5_NATIVE_DISPLAY";

    // Bot: Fahrenheit 1.0.0 attaches its crash handler as a debugger, and Windows gives a debugged FFX its slow debug heap
    // unless this is set.
    private const string NoDebugHeapFlag = "_NO_DEBUG_HEAP";

    public async Task<FfxStart> StartAsync(Checkout checkout, bool nativeDisplay, CancellationToken ct)
    {
        await BuildModAsync(checkout, ct);
        return await StartBuiltAsync(checkout, nativeDisplay, ct);
    }

    // Bot: A failed build throws before anything is stopped, so the FFX already running keeps going.
    public Task BuildModAsync(Checkout checkout, CancellationToken ct) => builder.BuildAsync(checkout, ct);

    // Bot: Starts FFX on the checkout's mod as BuildModAsync left it.
    public async Task<FfxStart> StartBuiltAsync(Checkout checkout, bool nativeDisplay, CancellationToken ct)
    {
        var build = new RunnerBuild(checkout.Root, mod.BuildHash(checkout), nativeDisplay);
        if (ownership.Owned("FFX") is { } running && running.Build == build) return new FfxStart(running.Pid, true, 0, frameGate.HeldAtBoot, build);

        Stop();

        DesktopSession.Require("FFX");
        var clock = Stopwatch.StartNew();
        uint previousSession = driver.Session;
        var before = Process.GetProcessesByName("FFX").Select(p => p.Id).ToHashSet();

        await fahrenheit.InstallAsync(checkout, ct);
        string stage0 = Path.Combine(paths.FahrenheitBin, "fhstage0.exe");
        if (!File.Exists(stage0)) throw new HarnessException($"no {stage0}");
        mod.Deploy(checkout);

        // Bot: A shell-executed process takes the daemon's environment, so the flags are set on the daemon itself.
        Environment.SetEnvironmentVariable(NoDebugHeapFlag, "1");
        Environment.SetEnvironmentVariable(NativeDisplayFlag, nativeDisplay ? "1" : null);
        Process launcher = Process.Start(new ProcessStartInfo(stage0, @"..\..\FFX.exe")
        {
            WorkingDirectory = paths.FahrenheitBin,
            UseShellExecute  = true,
        }) ?? throw new HarnessException("fhstage0 didn't start");
        ownership.Adopt(launcher, build);
        log.Info($"started fhstage0 pid {launcher.Id}, native display {(nativeDisplay ? "on" : "off")}");

        // Bot: Not cancellable: an unadopted game would read as the user's.
        Process game = await WaitForNewGameAsync(before);
        ownership.Adopt(game, build);
        log.Info($"FFX pid {game.Id} is the harness's");

        while (driver.Session == previousSession || !(frameGate.HeldAtBoot || await driver.IsTickingAsync(TimeSpan.FromSeconds(1), ct)))
        {
            if (game.HasExited) throw new HarnessException("FFX exited during boot; see the newest fahrenheit/logs folder");
            if (clock.Elapsed > ReadyTimeout) throw new HarnessException($"FFX started but its game harness neither held at its first frame nor ticked within {ReadyTimeout.TotalSeconds:0}s; is the current mod deployed?");
            await Task.Delay(BootPoll, ct);
        }

        return new FfxStart(game.Id, false, Math.Round(clock.Elapsed.TotalSeconds, 1), frameGate.HeldAtBoot, build);
    }

    // Bot: For the standalone game, which launches FFX itself: builds the checkout's mod and names the build its FFX runs,
    // which a running game's FFX is compared against.
    public async Task<RunnerBuild> BuildForGameLaunchAsync(Checkout checkout, CancellationToken ct)
    {
        await BuildModAsync(checkout, ct);
        return new RunnerBuild(checkout.Root, mod.BuildHash(checkout), false);
    }

    // Bot: The harness's FFX stops, and the checkout's Fahrenheit and the mod BuildForGameLaunchAsync built are put in place
    // for the FFX the game starts.
    public async Task<GameLaunchedFfx> PrepareForGameLaunchAsync(Checkout checkout, RunnerBuild build, CancellationToken ct)
    {
        Stop();
        await fahrenheit.InstallAsync(checkout, ct);
        mod.Deploy(checkout);
        Environment.SetEnvironmentVariable(NativeDisplayFlag, null);
        return new GameLaunchedFfx(ownership, build, log);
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
        autoSave.Restore();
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
