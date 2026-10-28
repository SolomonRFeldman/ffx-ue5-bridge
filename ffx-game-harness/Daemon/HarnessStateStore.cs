using System.Collections.Generic;
using System.IO;
using System.Text.Json;

namespace FfxGameHarness;

// Bot: A process the harness knows by pid and start time, so a reused pid is never mistaken for it.
internal sealed record TrackedProcess(string Name, int Pid, long StartTicks);

internal sealed class HarnessState
{
    public List<TrackedProcess> Owned       { get; set; } = [];
    public List<TrackedProcess> Lent        { get; set; } = [];
    public bool                 UserClaim   { get; set; }
    public bool                 FfxDebugger { get; set; }
}

// Bot: Persists ownership across daemon restarts, so a restarted daemon never mistakes its own game for the user's.
internal sealed class HarnessStateStore(HarnessPaths paths)
{
    public HarnessState Load()
    {
        if (!File.Exists(paths.StateFile)) return new HarnessState();
        return JsonSerializer.Deserialize<HarnessState>(File.ReadAllText(paths.StateFile), HarnessProtocol.Json) ?? new HarnessState();
    }

    // Bot: Written beside the file and swapped in, so a daemon killed mid-save leaves the old state, not half a file.
    public void Save(HarnessState state)
    {
        string staging = paths.StateFile + ".new";
        File.WriteAllText(staging, JsonSerializer.Serialize(state, HarnessProtocol.Json));
        File.Move(staging, paths.StateFile, overwrite: true);
    }
}
