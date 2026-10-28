using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;

namespace FfxGameHarness;

internal sealed record Ue5Frame(long Tick, Ue5ListedSlot[] Listed);
internal sealed record Ue5ListedSlot(int Slot, int Model, uint Gen, int ReplacedBy, Ue5Spawned[] Spawned, Ue5Placement Placement);
internal sealed record Ue5Spawned(string Class, double[] Loc, double[] Rot, bool Hidden);
internal sealed record Ue5Placement(string Result, uint Frame, double[]? Loc, double[]? Rot, bool Drawn);

// Bot: One recorded run's UE5 trace, loaded for checking.
internal sealed class RunTrace
{
    private RunTrace(List<Ue5Frame> ue5Frames, bool ue5Traced)
    {
        Ue5Frames = ue5Frames;
        Ue5Traced = ue5Traced;
    }

    public IReadOnlyList<Ue5Frame> Ue5Frames { get; }
    public bool Ue5Traced { get; }

    public static RunTrace Load(string directory, bool ue5Traced)
        => new(ue5Traced ? ReadFrames(Path.Combine(directory, SessionRecorder.Ue5File)) : [], ue5Traced);

    private static List<Ue5Frame> ReadFrames(string path)
    {
        var frames = new List<Ue5Frame>();
        if (!File.Exists(path)) return frames;

        int number = 0;
        foreach (string line in File.ReadLines(path))
        {
            number++;
            if (line.Length == 0) continue;
            try
            {
                frames.Add(JsonSerializer.Deserialize<Ue5Frame>(line, HarnessProtocol.Json)!);
            }
            catch (JsonException ex)
            {
                throw new HarnessException($"{path} line {number} isn't valid JSON (a NaN transform prints as nan): {ex.Message}");
            }
        }
        return frames;
    }
}
