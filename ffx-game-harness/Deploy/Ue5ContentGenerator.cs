using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Builds a checkout's UE5 Content with its own generate-content.ps1, when its inputs changed since the last build.
internal sealed class Ue5ContentGenerator(HarnessPaths paths, LoggedProcess process)
{
    public Task GenerateAsync(Checkout checkout, CancellationToken ct)
        => process.RunAsync("UE5 content generation", "pwsh",
                            $"-NoProfile -ExecutionPolicy Bypass -File \"{Path.Combine(checkout.Root, "ue5-tools", "generate-content.ps1")}\" -IfChanged",
                            paths.Ue5ContentLog, ct);
}
