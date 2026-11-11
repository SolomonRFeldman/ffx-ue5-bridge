using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;

namespace FfxGameHarness;

public sealed record CaptureWindow(string Source, nint Window);

// Bot: The windows captures and recordings are taken of, by source name, and the folder each capture goes in.
internal static class CaptureWindows
{
    public const string Ffx = "ffx";
    public const string Ue5 = "ue5";

    private static readonly Dictionary<string, string> ProcessBySource = new() { [Ffx] = "FFX", [Ue5] = HarnessProcesses.Editor };

    public static IReadOnlyList<string> AllSources => [Ffx, Ue5];

    public static (List<CaptureWindow> Found, List<string> NotRunning, List<string> NotDisplayed) Find(HarnessProcesses processes,
                                                                                                      IEnumerable<string> sources)
    {
        var found        = new List<CaptureWindow>();
        var notRunning   = new List<string>();
        var notDisplayed = new List<string>();
        foreach (string source in sources)
        {
            if (!ProcessBySource.TryGetValue(source, out string? process))
                throw new HarnessException($"unknown window '{source}'; pick from {string.Join(", ", AllSources)}");

            Process[] running = processes.ByName(process);
            nint window = running.Select(WindowCapture.WindowToCapture).FirstOrDefault(h => h != 0);
            if (window != 0) found.Add(new CaptureWindow(source, window));
            else if (running.Length > 0) notDisplayed.Add(source);
            else notRunning.Add(source);
        }
        return (found, notRunning, notDisplayed);
    }

    public static string CreateFolder(HarnessPaths paths, string? label)
    {
        string name = DateTime.Now.ToString("yyyyMMdd-HHmmss-fff") + (string.IsNullOrWhiteSpace(label) ? "" : "-" + Sanitise(label));
        string dir  = Path.Combine(paths.CaptureDir, name);
        Directory.CreateDirectory(dir);
        return dir;
    }

    private static string Sanitise(string label)
        => new(label.Select(c => char.IsLetterOrDigit(c) || c == '-' ? c : '-').ToArray());
}
