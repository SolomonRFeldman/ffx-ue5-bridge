using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

public sealed record Ue5Start(bool AlreadyRunning, int Pid, double BootSeconds);

// Bot: Starts and stops the UE5 editor the harness owns, straight into a play session in the project's startup map.
// It never stops an editor it didn't start. Ready means the plugin's trace channel answers from a play world.
internal sealed class Ue5Launcher(HarnessPaths paths, HarnessOwnership ownership, OwnedProcessStopper stopper, GameHarnessTraceClient trace, DaemonLog log)
{
    private const string ProcessName = "UnrealEditor";

    private static readonly TimeSpan ReadyTimeout = TimeSpan.FromMinutes(10);
    private static readonly TimeSpan PollInterval = TimeSpan.FromSeconds(2);
    private static readonly TimeSpan StopTimeout  = TimeSpan.FromSeconds(60);

    public async Task<Ue5Start> StartAsync(CancellationToken ct)
    {
        IReadOnlyList<int> owned = ownership.OwnedPids(ProcessName);
        if (owned.Count > 0)
        {
            if (await trace.IsPlayingAsync(ct)) return new Ue5Start(true, owned[0], 0);
            throw new HarnessException($"the harness's editor (pid {owned[0]}) runs but isn't in a play session; stop_ue5 and start_ue5 again");
        }

        IReadOnlyList<int> lent = ownership.LentPids(ProcessName);
        if (lent.Count > 0) throw new HarnessException($"the user's lent editor (pid {lent[0]}) is running; drive it, no start_ue5 needed");

        DesktopSession.Require("the UE5 editor");
        HarnessConfig config = HarnessConfig.Load(paths);
        string script = WriteStartPlayScript();
        var clock = Stopwatch.StartNew();

        Process editor = Process.Start(new ProcessStartInfo(config.Ue5Editor, $"\"{config.Ue5Project}\" -ExecCmds=\"py {script}\"")
        {
            UseShellExecute = true,
        }) ?? throw new HarnessException("the UE5 editor didn't start");
        ownership.Adopt(editor);
        log.Info($"started {ProcessName} pid {editor.Id}");

        while (!await trace.IsPlayingAsync(ct))
        {
            if (editor.HasExited) throw new HarnessException($"the editor exited during startup (code {editor.ExitCode}); see the project's Saved/Logs");
            if (clock.Elapsed > ReadyTimeout)
                throw new HarnessException($"the editor didn't reach a play session within {ReadyTimeout.TotalMinutes:0} minutes; it may be compiling shaders, or the start script failed (Saved/Logs)");
            await Task.Delay(PollInterval, ct);
        }

        return new Ue5Start(false, editor.Id, Math.Round(clock.Elapsed.TotalSeconds, 1));
    }

    public IReadOnlyList<int> Stop()
    {
        IReadOnlyList<int> stopped = stopper.Stop(ProcessName, StopTimeout);
        if (stopped.Count > 0) log.Info($"stopped {ProcessName} pid {string.Join(", ", stopped)}");
        return stopped;
    }

    // Bot: Queues play-in-editor once the editor ticks, run by "-ExecCmds=py <path>" (-ExecutePythonScript would close
    // the editor after it). The console command can't quote, so the path has forward slashes and no spaces.
    private static string WriteStartPlayScript()
    {
        string path = Path.Combine(Path.GetTempPath(), "ffx-game-harness-start-play.py").Replace('\\', '/');
        if (path.Contains(' ')) throw new HarnessException($"the temp folder path has spaces, which the editor's py command can't take: {path}");

        File.WriteAllText(path, "import unreal\nunreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play()\n");
        return path;
    }
}
