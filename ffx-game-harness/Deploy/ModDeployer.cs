using System.IO;

namespace FfxGameHarness;

// Bot: Copies a checkout's mod build (its fahrenheit/mods/ffx-ue5/bin) out to where Fahrenheit loads it, the game
// folder's fahrenheit/mods/ffx-ue5, as launch_fh.bat does.
internal sealed class ModDeployer(HarnessPaths paths, DaemonLog log)
{
    private static readonly string[] BuildOutputs = ["ffx-ue5.dll", "ffx-ue5.pdb", "ffx-ue5.deps.json", "ffx-ue5.runtimeconfig.json"];

    public string BuildHash(Checkout checkout)
    {
        foreach (string file in BuildOutputs)
        {
            string built = Path.Combine(checkout.ModBuildDir, file);
            if (!File.Exists(built)) throw new HarnessException($"no {built}; build the mod there with build.ps1");
        }
        return ContentHash.Of(checkout.ModBuildDir, BuildOutputs);
    }

    public void Deploy(Checkout checkout)
    {
        foreach (string file in BuildOutputs)
            File.Copy(Path.Combine(checkout.ModBuildDir, file), Path.Combine(Checkout.ModDirOf(paths.GameDir), file), overwrite: true);
        log.Info($"deployed the mod from {checkout.Root}");
    }
}
