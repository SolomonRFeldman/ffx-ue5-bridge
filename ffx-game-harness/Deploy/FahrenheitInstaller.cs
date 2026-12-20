using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Puts the Fahrenheit release a checkout names in the game folder's fahrenheit/bin, with the checkout's own
// install-fahrenheit.ps1, as launch-ffx.ps1 does. A checkout from before that script runs on the release already there.
internal sealed class FahrenheitInstaller(HarnessPaths paths, LoggedProcess process, DaemonLog log)
{
    public async Task InstallAsync(Checkout checkout, CancellationToken ct)
    {
        string script = Path.Combine(checkout.Root, "install-fahrenheit.ps1");
        if (!File.Exists(script))
        {
            log.Info($"{checkout.Root} names no Fahrenheit release; keeping the one in {paths.FahrenheitBin}");
            return;
        }
        await process.RunAsync("Fahrenheit install", "pwsh",
                               $"-NoProfile -ExecutionPolicy Bypass -File \"{script}\" -GameFolder \"{paths.GameDir}\"",
                               paths.FahrenheitInstallLog, ct);
    }
}
