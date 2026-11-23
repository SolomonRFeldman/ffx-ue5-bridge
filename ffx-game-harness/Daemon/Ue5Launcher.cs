using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

public sealed record Ue5Start(int Pid, bool AlreadyRunning, double BootSeconds, RunnerBuild Build);

// Bot: Starts and stops the UE5 editor the harness owns, straight into a play session in its own window on the project's startup map, after
// deploying the caller's checkout's plugin and building it; starting leaves the harness's editor running when it is
// playing that plugin source with the same UE5 mods already, else restarts it. It never stops an editor it didn't start. Ready means the plugin's trace channel answers from a play world.
internal sealed class Ue5Launcher(HarnessPaths paths, HarnessOwnership ownership, OwnedProcessStopper stopper, PluginDeployer deployer,
                                  PluginBuilder builder, GameHarnessTraceClient trace, DaemonLog log)
{
    private const string ProcessName = "UnrealEditor";
    private const string PlayCommand = "ffx.Harness.PlayInWindow"; // Bot: FFXGameHarnessPlayCommand.cpp

    private static readonly TimeSpan ReadyTimeout = TimeSpan.FromMinutes(10);
    private static readonly TimeSpan PollInterval = TimeSpan.FromSeconds(2);
    private static readonly TimeSpan StopTimeout  = TimeSpan.FromSeconds(60);

    public async Task<Ue5Start> StartAsync(Checkout checkout, IReadOnlyList<string> requestedMods, CancellationToken ct)
    {
        HarnessConfig config = HarnessConfig.Load(paths);
        Ue5ModSelection mods = Ue5ModSelection.Resolve(config, requestedMods);
        var build = new RunnerBuild(checkout.Root, deployer.SourceHash(checkout), null, null, mods.Key);
        if (ownership.Owned(ProcessName) is { } running && running.Build == build && await trace.IsPlayingAsync(ct))
            return new Ue5Start(running.Pid, true, 0, build);

        Stop();

        DesktopSession.Require("the UE5 editor");
        deployer.Deploy(checkout, config.Ue5PluginDir);
        await builder.BuildAsync(config, mods, ct);

        var clock = Stopwatch.StartNew();

        Process editor = Process.Start(new ProcessStartInfo(config.Ue5Editor, $"\"{config.Ue5Project}\"{mods.EditorArgument} -ExecCmds=\"{PlayCommand}\"")
        {
            UseShellExecute = true,
        }) ?? throw new HarnessException("the UE5 editor didn't start");
        ownership.Adopt(editor, build);
        log.Info($"started {ProcessName} pid {editor.Id}");

        while (!await trace.IsPlayingAsync(ct))
        {
            if (editor.HasExited) throw new HarnessException($"the editor exited during startup (code {editor.ExitCode}); see the project's Saved/Logs");
            if (clock.Elapsed > ReadyTimeout)
                throw new HarnessException($"the editor didn't reach a play session within {ReadyTimeout.TotalMinutes:0} minutes; it may be compiling shaders, or the checkout's FFXBridge predates {PlayCommand} (Saved/Logs)");
            await Task.Delay(PollInterval, ct);
        }

        return new Ue5Start(editor.Id, false, Math.Round(clock.Elapsed.TotalSeconds, 1), build);
    }

    public IReadOnlyList<int> Stop()
    {
        IReadOnlyList<int> stopped = stopper.Stop(ProcessName, StopTimeout);
        if (stopped.Count > 0) log.Info($"stopped {ProcessName} pid {string.Join(", ", stopped)}");
        return stopped;
    }
}
