using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json.Nodes;

namespace FfxGameHarness;

// Bot: Runs checks over a recording already on disk, e.g. an older run against a new or changed check.
internal static class RecordingCheck
{
    public static IReadOnlyList<CheckResult> Run(string directory, IReadOnlyList<string> checks)
    {
        if (!Directory.Exists(directory)) throw new HarnessException($"no recording at {directory}");

        RunTrace trace = RunTrace.Load(directory, Ue5Traced(directory));
        return checks.Select(c => ReplacementChecks.Run(c, trace)).ToList();
    }

    // Bot: The report says whether UE5's trace was confirmed closed; a recording without one never finished.
    private static bool Ue5Traced(string directory)
    {
        string path = Path.Combine(directory, ScenarioRunner.ReportFile);
        if (!File.Exists(path)) throw new HarnessException($"no {ScenarioRunner.ReportFile} in {directory}: that run didn't finish");
        return JsonNode.Parse(File.ReadAllText(path))?["recording"]?["ue5_traced"]?.GetValue<bool>()
            ?? throw new HarnessException($"{path} has no recording.ue5_traced");
    }
}
