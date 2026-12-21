using System;
using System.Diagnostics;
using System.IO;
using System.IO.Pipes;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

// Bot: The one process that owns the harness: the game it started, the lease and the user's claim. Agents' MCP servers
// and the user's commands reach it over a named pipe; the first of them to need it starts it. When a new harness build
// lands it hands the lease over and starts that build in its place, which waits (--after) for this one to exit.
internal static class HarnessDaemon
{
    private static string InstanceMutex => HarnessInstance.Qualify(@"Local\ffx-game-harness-daemon");

    public static async Task<int> RunAsync(string[] args)
    {
        if (args is ["--after", var pid]) WaitForExit(int.Parse(pid));

        bool restart;
        using (var instance = new Mutex(true, InstanceMutex, out bool isOnly))
        {
            if (!isOnly) return 0;
            restart = await ServeAsync();
        }

        if (restart) StartSuccessor();
        return 0;
    }

    private static async Task<bool> ServeAsync()
    {
        // Bot: Every FFX and editor the daemon starts inherits this; shell launches can't set it per process.
        Environment.SetEnvironmentVariable(GameHarnessLayout.LaunchFlag, "1");

        HarnessPaths paths = HarnessPaths.Locate();
        var log = new DaemonLog(paths);
        var processes = new HarnessProcesses();
        var ownership = new HarnessOwnership(new HarnessStateStore(paths), processes);
        var stopper = new OwnedProcessStopper(ownership);
        using var frameGate = new FrameGateClient();
        using var driver = new GameHarnessClient(frameGate);
        using var trace = new GameHarnessTraceClient();
        using var walkmesh = new WalkmeshReader();
        var ffx = new FfxCommands(driver);
        using var exits = new ExitsReader();
        var walker = new Walker(driver, walkmesh, exits);
        var autoSave = new AutoSaveGuard(paths, ownership, log);
        autoSave.Resume();
        var state = new StateSetup(ffx, autoSave);
        var loggedProcess = new LoggedProcess(log);
        var ffxLauncher = new FfxLauncher(paths, ownership, stopper, new ModBuilder(paths, loggedProcess),
                                          new FahrenheitInstaller(paths, loggedProcess, log), new ModDeployer(paths, log), autoSave,
                                          driver, frameGate, log);
        var ue5Launcher = new Ue5Launcher(paths, ownership, stopper, new Ue5PluginInstaller(paths, loggedProcess),
                                          new Ue5Builder(paths, loggedProcess), new Ue5ContentGenerator(paths, loggedProcess), trace,
                                          ffxLauncher, log);
        var ffmpeg   = new Ffmpeg();
        var recorder = new RecordingService(paths, processes, ffx, ffmpeg, new ShareEncoder(ffmpeg), new FrameStrip(ffmpeg));
        var lease = new HarnessLease(() =>
        {
            recorder.Discard();
            // Bot: During a claim the harness's FFX and editor are the user's to look at; the next start_* replaces them.
            if (ownership.Claimed) return;
            try { ffxLauncher.Stop(); }
            finally { ue5Launcher.Stop(); }
        });
        var queue       = new HarnessQueue();
        var connections = new ClientConnections();
        var ue5Frames   = new Ue5FrameRateReader();
        var status      = new HarnessStatus(ownership, lease, queue, ffx, frameGate, ue5Frames);
        var feed        = new ViewerFeed(driver, walkmesh, exits);
        var restart     = new DaemonRestart();
        var handoff     = new LeaseHandoff(paths, lease, connections, log);
        var builds      = new BuildWatcher(restart, recorder, log);
        var methods = new MethodRegistry(
        [
            new LeaseMethods(lease, queue, ownership, status, log),
            new RunnerMethods(ffxLauncher, ue5Launcher, new SaveLoader(ffxLauncher, ownership, autoSave, ffx)),
            new GameMethods(ffx, state, new RoomStateReader(ffx, paths)),
            new BattleMethods(ffx, state),
            new NavigationMethods(walker, new RoomLayout(ffx, walkmesh, exits)),
            new RecordingMethods(new ScenarioRunner(ffx, walker, new SessionRecorder(driver, trace), ownership, paths, log),
                                 recorder, new CaptureService(paths, processes, ffx), lease, ownership),
        ]);
        var handler = new HarnessRequestHandler(methods, ownership, lease, queue, status, feed, ffx, restart, new CallJournal(paths, log), paths, log);

        using var shutdown = new CancellationTokenSource();
        handler.ShutdownRequested += () =>
        {
            lease.Close();
            shutdown.CancelAfter(TimeSpan.FromMilliseconds(200));
        };

        bool restarting = false;
        _ = builds.WaitForRestartAsync(shutdown.Token).ContinueWith(t =>
        {
            if (!t.IsCompletedSuccessfully) return;
            restarting = true;
            handoff.Pass();
            lease.Close();
            shutdown.Cancel();
        }, TaskScheduler.Default);

        Task reaper  = new IdleLeaseReaper(lease, ownership, new PlayerPresence(ue5Frames), log).RunAsync(shutdown.Token);
        Task resumed = handoff.ResumeAsync(shutdown.Token);

        log.Info($"daemon started, pid {Environment.ProcessId}, harness build {builds.RunningBuild ?? "without a build-id (not built by build.ps1)"}, catalog {methods.Catalog.Version}");
        int connectionCount = 0;
        try
        {
            while (!shutdown.IsCancellationRequested)
            {
                var pipe = new NamedPipeServerStream(HarnessProtocol.PipeName, PipeDirection.InOut,
                                                     NamedPipeServerStream.MaxAllowedServerInstances,
                                                     PipeTransmissionMode.Byte, PipeOptions.Asynchronous);
                await pipe.WaitForConnectionAsync(shutdown.Token);
                _ = new HarnessConnection(pipe, ++connectionCount, handler, lease, connections, log).RunAsync(shutdown.Token);
            }
        }
        catch (OperationCanceledException) { }

        await reaper;
        try { await resumed; }
        catch (OperationCanceledException) { }
        log.Info(restarting ? "daemon stopped to restart onto the new harness build" : "daemon stopped");
        return restarting;
    }

    private static void WaitForExit(int pid)
    {
        try
        {
            using Process previous = Process.GetProcessById(pid);
            previous.WaitForExit(TimeSpan.FromSeconds(30));
        }
        catch (ArgumentException) { }
    }

    // Bot: The exe beside this one is the new build, though this process still runs the old.
    private static void StartSuccessor()
        => Process.Start(new ProcessStartInfo(Path.Combine(AppContext.BaseDirectory, "ffx-game-harness.exe"), $"daemon --after {Environment.ProcessId}")
        {
            UseShellExecute = true,
            WindowStyle     = ProcessWindowStyle.Hidden,
        });
}
