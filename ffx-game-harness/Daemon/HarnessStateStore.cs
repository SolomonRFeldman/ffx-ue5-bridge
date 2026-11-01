using System.Collections.Generic;
using System.IO;
using System.Text.Json;

namespace FfxGameHarness;

// Bot: A process the harness knows by pid and start time, so a reused pid is never mistaken for it.
internal sealed record TrackedProcess(string Name, int Pid, long StartTicks);

// Bot: A process the harness started, and the build it started it on.
internal sealed record OwnedProcess(string Name, int Pid, long StartTicks, RunnerBuild? Build)
{
    public bool Is(TrackedProcess process) => process == new TrackedProcess(Name, Pid, StartTicks);
}

internal sealed class HarnessState
{
    public List<OwnedProcess>   Owned       { get; set; } = [];
    public bool                 UserClaim   { get; set; }
    public string?              ClaimReason { get; set; }
    public string?              HandedOverBy { get; set; }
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
