using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Builds the UE5 project's editor target with the engine's Build.bat, as AGENTS.md does. The editor must be closed:
// Live Coding blocks the build. Output goes to ffx-game-harness/run/ue5-build.log.
internal sealed class PluginBuilder(HarnessPaths paths, DaemonLog log)
{
    private const int ErrorLinesShown = 10;

    public async Task BuildAsync(HarnessConfig config, Ue5ModSelection mods, CancellationToken ct)
    {
        string buildBat = Path.GetFullPath(Path.Combine(Path.GetDirectoryName(config.Ue5Editor)!, "..", "..", "Build", "BatchFiles", "Build.bat"));
        if (!File.Exists(buildBat)) throw new HarnessException($"no {buildBat} beside the configured editor");

        string target = Path.GetFileNameWithoutExtension(config.Ue5Project) + "Editor";
        using var output = new StreamWriter(paths.Ue5BuildLog);
        var errors = new List<string>();
        using var build = new Process
        {
            StartInfo = new ProcessStartInfo(buildBat, $"{target} Win64 Development -Project=\"{config.Ue5Project}\"{mods.BuildArgument} -WaitMutex")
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
                if (line.Contains("error", StringComparison.OrdinalIgnoreCase) && errors.Count < ErrorLinesShown) errors.Add(line);
            }
        }
        build.OutputDataReceived += (_, line) => Record(line.Data);
        build.ErrorDataReceived  += (_, line) => Record(line.Data);

        var clock = Stopwatch.StartNew();
        build.Start();
        build.BeginOutputReadLine();
        build.BeginErrorReadLine();
        log.Info($"building {target}, pid {build.Id}");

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
        log.Info($"built {target} in {clock.Elapsed.TotalSeconds:0}s, exit {build.ExitCode}");

        if (build.ExitCode != 0)
            throw new HarnessException($"the UE5 build failed (exit {build.ExitCode}):\n{string.Join("\n", errors)}\nfull log: {paths.Ue5BuildLog}");
    }
}
