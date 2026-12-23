using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Builds a checkout's ffx-ue5-bridge mod into its ffx/bin, as build.ps1 does. Output goes to
// ffx-game-harness/run/mod-build.log. Build servers are off: one left running would hold the build's output pipes open,
// and the build would never read as finished.
internal sealed class ModBuilder(HarnessPaths paths, LoggedProcess process)
{
    public Task BuildAsync(Checkout checkout, CancellationToken ct)
        => process.RunAsync("ffx-ue5-bridge mod build", "dotnet",
                          $"build \"{Path.Combine(Checkout.ModDirOf(checkout.Root), "ffx-ue5-bridge.csproj")}\" -c Release -p:Platform=x86 -nologo --disable-build-servers",
                          paths.ModBuildLog, ct);
}
