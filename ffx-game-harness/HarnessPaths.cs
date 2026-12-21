using System.IO;

namespace FfxGameHarness;

// Bot: Where the harness finds the game, and where in the main checkout it keeps its runtime state, logs and reports.
internal sealed class HarnessPaths
{
    private HarnessPaths(string gameDir, string harnessDir, LocalSettings settings)
    {
        GameDir  = gameDir;
        Settings = settings;
        RunDir   = Path.Combine(harnessDir, HarnessInstance.Qualify("run"));
        Directory.CreateDirectory(RunDir);
    }

    public LocalSettings Settings { get; }

    public string GameDir       { get; }
    public string RunDir        { get; }
    public string FahrenheitBin => Path.Combine(GameDir, "fahrenheit", "bin");
    public string DeployedModDir => Path.Combine(GameDir, "fahrenheit", "mods", "ffx-ue5");
    public string ReportDir     => Path.Combine(RunDir, "reports");
    public string CaptureDir    => Path.Combine(RunDir, "captures");
    public string StateFile     => Path.Combine(RunDir, "state.json");
    public string HandoffFile   => Path.Combine(RunDir, "handoff.json");
    public string DaemonLog     => Path.Combine(RunDir, "daemon.log");
    public string CallJournal   => Path.Combine(RunDir, "calls.jsonl");
    public string PreviousCallJournal => Path.Combine(RunDir, "calls.1.jsonl");
    public string Ue5PluginInstallLog => Path.Combine(RunDir, "ue5-plugin-install.log");
    public string Ue5BuildLog   => Path.Combine(RunDir, "ue5-build.log");
    public string Ue5ContentLog => Path.Combine(RunDir, "ue5-content.log");
    public string ModBuildLog   => Path.Combine(RunDir, "mod-build.log");
    public string FahrenheitInstallLog => Path.Combine(RunDir, "fahrenheit-install.log");

    public static HarnessPaths Locate()
    {
        RepoPaths repo = RepoPaths.Read();
        return new HarnessPaths(repo.GameFolder, Path.GetDirectoryName(repo.SettingsFile)!, new LocalSettings(repo.SettingsFile));
    }
}
