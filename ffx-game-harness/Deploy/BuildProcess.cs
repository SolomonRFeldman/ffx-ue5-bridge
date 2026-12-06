using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Runs one build command to the end, its output in a log file, and fails with its first error lines. Cancelling
// kills the build and everything it started.
internal sealed class BuildProcess(DaemonLog log)
{
    private const int ErrorLinesShown = 10;

    public async Task RunAsync(string what, string fileName, string arguments, string logFile, CancellationToken ct)
    {
        using var output = new StreamWriter(logFile);
        var errors = new List<string>();
        using var build = new Process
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
        build.OutputDataReceived += (_, line) => Record(line.Data);
        build.ErrorDataReceived  += (_, line) => Record(line.Data);

        var clock = Stopwatch.StartNew();
        build.Start();
        build.BeginOutputReadLine();
        build.BeginErrorReadLine();
        log.Info($"building {what}, pid {build.Id}");

        try
        {
            await build.WaitForExitAsync(ct);
        }
        catch (OperationCanceledException)
        {
            build.Kill(entireProcessTree: true);
            build.WaitForExit();
            throw;
        }
        build.WaitForExit();
        lock (output) output.Flush();
        log.Info($"built {what} in {clock.Elapsed.TotalSeconds:0}s, exit {build.ExitCode}");

        if (build.ExitCode != 0)
            throw new HarnessException($"the {what} build failed (exit {build.ExitCode}):\n{string.Join("\n", errors)}\nfull log: {logFile}");
    }
}
