using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;

namespace FfxGameHarness;

// Bot: The fhstage0 and FFX the standalone game launches itself, as a player's does: each new one is
// adopted as the harness's, running the build the harness deployed for it, so it doesn't read as the user's.
internal sealed class GameLaunchedFfx(HarnessOwnership ownership, RunnerBuild build, DaemonLog log)
{
    private readonly Dictionary<string, HashSet<int>> _before = new[] { "fhstage0", "FFX" }
        .ToDictionary(name => name, name => Process.GetProcessesByName(name).Select(p => p.Id).ToHashSet());

    public Process? Stage0 { get; private set; }
    public Process? Game   { get; private set; }

    public void AdoptNew()
    {
        Stage0 ??= AdoptNew("fhstage0");
        Game   ??= AdoptNew("FFX");
    }

    private Process? AdoptNew(string name)
    {
        Process? started = Process.GetProcessesByName(name).FirstOrDefault(p => !_before[name].Contains(p.Id));
        if (started == null) return null;

        ownership.Adopt(started, build);
        log.Info($"the game started {name} pid {started.Id}; it's the harness's");
        return started;
    }
}
