using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Runs one command, such as a build, to the end, its output in a log file, and fails with its first error lines.
// Cancelling kills it and everything it started.
internal sealed class LoggedProcess(DaemonLog log)
{
    private const int ErrorLinesShown = 10;

    public async Task RunAsync(string what, string fileName, string arguments, string logFile, CancellationToken ct)
    {
        using var output = new StreamWriter(logFile);
        var errors = new List<string>();
        using var process = new Process
        {
            StartInfo = new ProcessStartInfo(fileName, arguments)
            {
                UseShellExecute        = false,
                CreateNoWindow         = true,
                RedirectStandardOutput = true,
                RedirectStandardError  = true,
            },
        };
        void Record(string? line)
        {
            if (line == null) return;
            lock (output)
            {
                output.WriteLine(line);
                if (line.Contains("error", StringComparison.OrdinalIgnoreCase) && errors.Count < ErrorLinesShown && !errors.Contains(line.Trim()))
                    errors.Add(line.Trim());
            }
        }
        process.OutputDataReceived += (_, line) => Record(line.Data);
        process.ErrorDataReceived  += (_, line) => Record(line.Data);

        var clock = Stopwatch.StartNew();
        process.Start();
        process.BeginOutputReadLine();
        process.BeginErrorReadLine();
        log.Info($"running the {what}, pid {process.Id}");

        try
        {
            await process.WaitForExitAsync(ct);
        }
        catch (OperationCanceledException)
        {
            process.Kill(entireProcessTree: true);
            process.WaitForExit();
            throw;
        }
        process.WaitForExit();
        lock (output) output.Flush();
        log.Info($"the {what} took {clock.Elapsed.TotalSeconds:0}s, exit {process.ExitCode}");

        if (process.ExitCode != 0)
            throw new HarnessException($"the {what} failed (exit {process.ExitCode}):\n{string.Join("\n", errors)}\nfull log: {logFile}");
    }
}
