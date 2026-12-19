using System;
using System.IO;

namespace FfxGameHarness;

// Bot: Where the harness finds the game, and where it keeps its runtime state, logs and reports.
internal sealed class HarnessPaths
{
    private HarnessPaths(string gameDir)
    {
        GameDir = gameDir;
        RunDir  = Path.Combine(gameDir, "ffx-game-harness", HarnessInstance.Qualify("run"));
        Directory.CreateDirectory(RunDir);
    }

    public string GameDir       { get; }
    public string RunDir        { get; }
    public string FahrenheitBin => Path.Combine(GameDir, "fahrenheit", "bin");
    public string ReportDir     => Path.Combine(RunDir, "reports");
    public string CaptureDir    => Path.Combine(RunDir, "captures");
    public string StateFile     => Path.Combine(RunDir, "state.json");
    public string HandoffFile   => Path.Combine(RunDir, "handoff.json");
    public string DaemonLog     => Path.Combine(RunDir, "daemon.log");
    public string CallJournal   => Path.Combine(RunDir, "calls.jsonl");
    public string PreviousCallJournal => Path.Combine(RunDir, "calls.1.jsonl");
    public string Ue5BuildLog   => Path.Combine(RunDir, "ue5-build.log");
    public string ModBuildLog   => Path.Combine(RunDir, "mod-build.log");
    public string FahrenheitInstallLog => Path.Combine(RunDir, "fahrenheit-install.log");
    public string ConfigFile    => Path.Combine(GameDir, "ffx-game-harness", "harness.local.json");

    public static HarnessPaths Locate()
    {
        for (DirectoryInfo? dir = new(AppContext.BaseDirectory); dir != null; dir = dir.Parent)
        {
            if (File.Exists(Path.Combine(dir.FullName, "FFX.exe")))
                return new HarnessPaths(dir.FullName);
        }
        throw new InvalidOperationException($"no FFX.exe above {AppContext.BaseDirectory}; ffx-game-harness must be built inside the game folder");
    }
}
