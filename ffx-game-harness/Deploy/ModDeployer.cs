using System.IO;

namespace FfxGameHarness;

// Bot: Copies a checkout's mod build (its fahrenheit/mods/ffx-ue5/bin) out to where Fahrenheit loads it, the game
// folder's fahrenheit/mods/ffx-ue5, as launch-ffx.ps1 does.
internal sealed class ModDeployer(HarnessPaths paths, DaemonLog log)
{
    private static readonly string[] BuildOutputs = ["ffx-ue5.dll", "ffx-ue5.pdb", "ffx-ue5.deps.json", "ffx-ue5.runtimeconfig.json"];

    // Bot: Missing from a checkout from before the build wrote it; the one already deployed stays.
    private const string Manifest = "ffx-ue5.manifest.json";

    public string BuildHash(Checkout checkout)
    {
        foreach (string file in BuildOutputs)
        {
            string built = Path.Combine(checkout.ModBuildDir, file);
            if (!File.Exists(built)) throw new HarnessException($"no {built} after building the mod");
        }
        return ContentHash.Of(checkout.ModBuildDir, BuildOutputs);
    }

    public void Deploy(Checkout checkout)
    {
        string deployed = Checkout.ModDirOf(paths.GameDir);
        Directory.CreateDirectory(deployed);
        foreach (string file in BuildOutputs)
            File.Copy(Path.Combine(checkout.ModBuildDir, file), Path.Combine(deployed, file), overwrite: true);

        string manifest = Path.Combine(checkout.ModBuildDir, Manifest);
        if (File.Exists(manifest)) File.Copy(manifest, Path.Combine(deployed, Manifest), overwrite: true);
        log.Info($"deployed the mod from {checkout.Root}");
    }
}
