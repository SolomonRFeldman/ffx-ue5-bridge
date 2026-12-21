using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

public sealed record Ue5Start(int Pid, bool AlreadyRunning, double BootSeconds, RunnerBuild Build);

// Bot: Starts and stops the UE5 editor the harness owns, straight into a play session in its own window on the project's startup map, after
// building the caller's checkout's project; starting leaves the harness's editor running when it is
// playing that source with the same UE5 mods already, else restarts it. It never stops an editor it didn't start. Ready means FFXBridge's trace channel answers from a play world,
// and, for the standalone game, that the FFX it launches itself has started.
internal sealed class Ue5Launcher(HarnessPaths paths, HarnessOwnership ownership, OwnedProcessStopper stopper,
                                  Ue5PluginInstaller plugins, Ue5Builder builder, Ue5ContentGenerator content,
                                  GameHarnessTraceClient trace, FfxLauncher ffx, DaemonLog log)
{
    private const string ProcessName = "UnrealEditor";
    private const string PlayCommand = "ffx.Harness.PlayInWindow"; // Bot: FFXGameHarnessPlayCommand.cpp
    // Bot: FFXGameLaunchSubsystem.cpp; the harness's editor leaves FFX to start_ffx.
    private const string NoAutoLaunch = "-FFXNoAutoLaunch";
    // Bot: UE5 mutes itself while its window isn't focused, as the harness's always is; recordings take its sound.
    private const string PlayWhileUnfocused = "au.DisableAppVolume 1";

    private static readonly TimeSpan ReadyTimeout     = TimeSpan.FromMinutes(10);
    private static readonly TimeSpan FfxLaunchTimeout = TimeSpan.FromSeconds(60);
    private static readonly TimeSpan PollInterval     = TimeSpan.FromSeconds(2);
    private static readonly TimeSpan StopTimeout      = TimeSpan.FromSeconds(60);

    // Bot: The project run as the game, as it ships: no editor UI, straight into the default map, launching FFX itself, in
    // a window the size of the play window (FFXGameHarnessPlayCommand.cpp). Game mode ignores the display's DPI unless
    // allowed, which would stretch that window by the DPI scale.
    private const string StandaloneGame =
        "-game -windowed -ResX=2560 -ResY=1440 -ini:Engine:[/Script/Engine.UserInterfaceSettings]:bAllowHighDPIInGameMode=True";

    public async Task<Ue5Start> StartAsync(Checkout checkout, IReadOnlyList<string> requestedMods, bool standalone, CancellationToken ct)
    {
        HarnessConfig config = HarnessConfig.Load(paths.Settings);
        Ue5ModSelection mods = Ue5ModSelection.Resolve(checkout, requestedMods);
        var build = new RunnerBuild(checkout.Root, Ue5Source.HashOf(checkout), null, mods.Key, standalone ? true : null);
        RunnerBuild? gameFfxBuild = standalone ? await ffx.BuildForGameLaunchAsync(checkout, ct) : null;
        if (ownership.Owned(ProcessName) is { } running && running.Build == build
            && (!standalone || ownership.Owned("FFX")?.Build == gameFfxBuild) && await trace.IsPlayingAsync(ct))
            return new Ue5Start(running.Pid, true, 0, build);

        Stop();

        DesktopSession.Require("the UE5 editor");
        await plugins.InstallAsync(checkout, ct);
        await builder.BuildAsync(config, checkout, mods, ct);
        await content.GenerateAsync(checkout, ct);
        GameLaunchedFfx? gameFfx = gameFfxBuild != null ? await ffx.PrepareForGameLaunchAsync(checkout, gameFfxBuild, ct) : null;

        var clock = Stopwatch.StartNew();

        // Bot: The game folder the mod was deployed to, whatever FFXBridge's own settings name.
        string gameFolder = $"-FFXGameDirectory=\"{paths.GameDir}\"";
        string playArguments = standalone ? $"{StandaloneGame} -ExecCmds=\"{PlayWhileUnfocused}\""
                                          : $"{NoAutoLaunch} -ExecCmds=\"{PlayCommand}, {PlayWhileUnfocused}\"";
        Process editor = Process.Start(new ProcessStartInfo(config.Ue5Editor, $"\"{checkout.Ue5Project}\"{mods.EditorArgument} {gameFolder} {playArguments}")
        {
            UseShellExecute = true,
        }) ?? throw new HarnessException("the UE5 editor didn't start");
        ownership.Adopt(editor, build);
        log.Info($"started {ProcessName} pid {editor.Id}{(standalone ? " as the standalone game, launching FFX itself" : "")}");

        while (!await trace.IsPlayingAsync(ct))
        {
            gameFfx?.AdoptNew();
            if (editor.HasExited) throw new HarnessException($"the editor exited during startup (code {editor.ExitCode}); see the project's Saved/Logs");
            if (clock.Elapsed > ReadyTimeout)
                throw new HarnessException($"the editor didn't reach a play session within {ReadyTimeout.TotalMinutes:0} minutes; it may be compiling shaders, or the checkout's FFXBridge predates {PlayCommand} (Saved/Logs)");
            await Task.Delay(PollInterval, ct);
        }
        if (gameFfx != null) await AwaitGameLaunchedFfxAsync(gameFfx, ct);

        return new Ue5Start(editor.Id, false, Math.Round(clock.Elapsed.TotalSeconds, 1), build);
    }

    // Bot: The game starts FFX as its engine starts, well before its play session, so by then fhstage0 runs unless the launch failed.
    private static async Task AwaitGameLaunchedFfxAsync(GameLaunchedFfx gameFfx, CancellationToken ct)
    {
        gameFfx.AdoptNew();
        if (gameFfx.Stage0 == null)
            throw new HarnessException("the game is playing but didn't start FFX; its play view and its log's FFXBridge lines say why (Saved/Logs)");

        var clock = Stopwatch.StartNew();
        while (gameFfx.Game == null)
        {
            if (gameFfx.Stage0.HasExited) throw new HarnessException("the game's fhstage0 exited without starting FFX; see the newest fahrenheit/logs folder");
            if (clock.Elapsed > FfxLaunchTimeout) throw new HarnessException($"the game's fhstage0 didn't start FFX within {FfxLaunchTimeout.TotalSeconds:0}s");
            await Task.Delay(PollInterval, ct);
            gameFfx.AdoptNew();
        }
    }

    public IReadOnlyList<int> Stop()
    {
        IReadOnlyList<int> stopped = stopper.Stop(ProcessName, StopTimeout);
        if (stopped.Count > 0) log.Info($"stopped {ProcessName} pid {string.Join(", ", stopped)}");
        return stopped;
    }
}
