using System.Collections.Generic;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

public sealed record CaptureResult(string Directory, uint? FfxTick, IReadOnlyList<CapturedImage> Images, IReadOnlyList<string> NotRunning,
                                   IReadOnlyList<string> NotDisplayed);

// Bot: Captures the FFX window and UE5's play window together, for a question the user answers by eye.
internal sealed class CaptureService(HarnessPaths paths, HarnessProcesses processes, FfxCommands ffx)
{
    public async Task<CaptureResult> CaptureAsync(string? label, CancellationToken ct)
    {
        string dir = CaptureWindows.CreateFolder(paths, label);

        uint? tick = await ffx.IsTickingAsync(ct) ? ffx.LastSnapshot().Tick : null;

        (List<CaptureWindow> windows, List<string> notRunning, List<string> notDisplayed) = CaptureWindows.Find(processes, CaptureWindows.AllSources);
        var images = new List<CapturedImage>();
        foreach (CaptureWindow window in windows)
            images.Add(WindowCapture.Save(window.Source, window.Window, Path.Combine(dir, window.Source + ".png")));

        return new CaptureResult(dir, tick, images, notRunning, notDisplayed);
    }
}
