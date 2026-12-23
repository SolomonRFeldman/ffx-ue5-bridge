using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Builds the editor target of a checkout's UE5 project with the engine's Build.bat, as AGENTS.md does. The editor must be closed:
// Live Coding blocks the build. Output goes to ffx-game-harness/run/ue5-build.log.
internal sealed class Ue5Builder(HarnessPaths paths, LoggedProcess process)
{
    public async Task BuildAsync(Ue5Engine engine, Checkout checkout, Ue5ModSelection mods, CancellationToken ct)
    {
        string target = Path.GetFileNameWithoutExtension(checkout.Ue5Project) + "Editor";
        await process.RunAsync($"{target} build", engine.BuildBat, $"{target} Win64 Development -Project=\"{checkout.Ue5Project}\"{mods.BuildArgument} -WaitMutex",
                             paths.Ue5BuildLog, ct);
    }
}
