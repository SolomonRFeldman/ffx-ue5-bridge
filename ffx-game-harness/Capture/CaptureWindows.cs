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

    private static readonly Dictionary<string, string> ProcessBySource = new() { [Ffx] = "FFX", [Ue5] = "UnrealEditor" };

    public static IReadOnlyList<string> AllSources => [Ffx, Ue5];

    public static (List<CaptureWindow> Found, List<string> NotRunning) Find(IEnumerable<string> sources)
    {
        var found      = new List<CaptureWindow>();
        var notRunning = new List<string>();
        foreach (string source in sources)
        {
            if (!ProcessBySource.TryGetValue(source, out string? process))
                throw new HarnessException($"unknown window '{source}'; pick from {string.Join(", ", AllSources)}");

            nint window = Process.GetProcessesByName(process).Select(WindowCapture.WindowToCapture).FirstOrDefault(h => h != 0);
            if (window == 0) notRunning.Add(source);
            else found.Add(new CaptureWindow(source, window));
        }
        return (found, notRunning);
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
