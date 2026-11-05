using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

public sealed record CaptureResult(string Directory, uint? FfxTick, IReadOnlyList<CapturedImage> Images, IReadOnlyList<string> NotRunning);

// Bot: Captures the FFX window and UE5's play window together, for a question the user answers by eye.
internal sealed class CaptureService(HarnessPaths paths, FfxCommands ffx)
{
    private static readonly (string Source, string Process)[] Sources = [("ffx", "FFX"), ("ue5", "UnrealEditor")];

    public async Task<CaptureResult> CaptureAsync(string? label, CancellationToken ct)
    {
        string name = DateTime.Now.ToString("yyyyMMdd-HHmmss-fff") + (string.IsNullOrWhiteSpace(label) ? "" : "-" + Sanitise(label));
        string dir  = Path.Combine(paths.CaptureDir, name);
        Directory.CreateDirectory(dir);

        uint? tick = await ffx.IsTickingAsync(ct) ? ffx.LastSnapshot().Tick : null;

        var images     = new List<CapturedImage>();
        var notRunning = new List<string>();
        foreach ((string source, string process) in Sources)
        {
            nint window = Process.GetProcessesByName(process).Select(WindowCapture.WindowToCapture).FirstOrDefault(h => h != 0);
            if (window == 0)
            {
                notRunning.Add(source);
                continue;
            }
            images.Add(WindowCapture.Save(source, window, Path.Combine(dir, source + ".png")));
        }

        return new CaptureResult(dir, tick, images, notRunning);
    }

    private static string Sanitise(string label)
        => new(label.Select(c => char.IsLetterOrDigit(c) || c == '-' ? c : '-').ToArray());
}
