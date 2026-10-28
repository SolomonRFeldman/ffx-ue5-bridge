using System;
using System.IO.Pipes;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

// Bot: The one process that owns the harness: the game it started, the lease and the user's claim. Agents' MCP servers
// and the user's commands reach it over a named pipe; the first of them to need it starts it.
internal static class HarnessDaemon
{
    private const string InstanceMutex = @"Local\ffx-game-harness-daemon";

    public static async Task<int> RunAsync()
    {
        using var instance = new Mutex(true, InstanceMutex, out bool isOnly);
        if (!isOnly) return 0;

        // Bot: Every FFX and editor the daemon starts inherits this; shell launches can't set it per process.
        Environment.SetEnvironmentVariable(GameHarnessLayout.LaunchFlag, "1");

        HarnessPaths paths = HarnessPaths.Locate();
        var log = new DaemonLog(paths);
        var ownership = new HarnessOwnership(new HarnessStateStore(paths));
        var stopper = new OwnedProcessStopper(ownership);
        var lease = new HarnessLease();
        using var driver = new GameHarnessClient();
        using var trace = new GameHarnessTraceClient();
        using var walkmesh = new WalkmeshReader();
        var ffx = new FfxCommands(driver);
        using var exits = new ExitsReader();
        var walker = new Walker(driver, walkmesh, exits);
        var handler = new HarnessRequestHandler(ownership, lease, new FfxLauncher(paths, ownership, stopper, driver, log),
                                            new Ue5Launcher(paths, ownership, stopper, trace, log), ffx,
                                            walker, new RoomLayout(ffx, walkmesh, exits),
                                            new ScenarioRunner(ffx, walker, new SessionRecorder(driver, trace), paths, log),
                                            new CaptureService(paths, ffx), paths, log);

        using var shutdown = new CancellationTokenSource();
        handler.ShutdownRequested += () => shutdown.CancelAfter(TimeSpan.FromMilliseconds(200));

        log.Info($"daemon started, pid {Environment.ProcessId}");
        int connections = 0;
        try
        {
            while (!shutdown.IsCancellationRequested)
            {
                var pipe = new NamedPipeServerStream(HarnessProtocol.PipeName, PipeDirection.InOut,
                                                     NamedPipeServerStream.MaxAllowedServerInstances,
                                                     PipeTransmissionMode.Byte, PipeOptions.Asynchronous);
                await pipe.WaitForConnectionAsync(shutdown.Token);
                _ = new HarnessConnection(pipe, ++connections, handler, lease, log).RunAsync(shutdown.Token);
            }
        }
        catch (OperationCanceledException) { }

        log.Info("daemon stopped");
        return 0;
    }
}
