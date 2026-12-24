using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Downloads the third-party plugins a checkout's UE5 project lacks or has outdated, with the checkout's own install-plugins.ps1.
internal sealed class Ue5PluginInstaller(HarnessPaths paths, LoggedProcess process)
{
    public Task InstallAsync(Checkout checkout, CancellationToken ct)
        => process.RunAsync("UE5 plugin install", "pwsh",
                            $"-NoProfile -ExecutionPolicy Bypass -File \"{Path.Combine(checkout.Root, "ue5-tools", "install-plugins.ps1")}\"",
                            paths.Ue5PluginInstallLog, ct);
}
