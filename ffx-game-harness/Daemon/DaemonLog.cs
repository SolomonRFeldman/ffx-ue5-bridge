using System;
using System.IO;

namespace FfxGameHarness;

// Bot: The daemon's log, UTC timestamps, at ffx-game-harness/run/daemon.log.
internal sealed class DaemonLog(HarnessPaths paths)
{
    private readonly object _lock = new();

    public void Info(string message) => Write("INFO", message);

    public void Error(string message) => Write("ERROR", message);

    private void Write(string level, string message)
    {
        lock (_lock) File.AppendAllText(paths.DaemonLog, $"{DateTime.UtcNow:yyyy-MM-dd HH:mm:ss.fff} {level} {message}{Environment.NewLine}");
    }
}
