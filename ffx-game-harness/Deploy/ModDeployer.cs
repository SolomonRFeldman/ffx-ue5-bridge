using System.IO;

namespace FfxGameHarness;

// Bot: Copies a checkout's mod build (its ffx/bin) out to where Fahrenheit loads it, the
// Fahrenheit folder's mods/ffx-ue5-bridge, as launch-ffx.ps1 does.
internal sealed class ModDeployer(HarnessPaths paths, DaemonLog log)
{
    private static readonly string[] BuildOutputs = ["ffx-ue5-bridge.dll", "ffx-ue5-bridge.pdb", "ffx-ue5-bridge.deps.json", "ffx-ue5-bridge.runtimeconfig.json"];

    // Bot: Missing from a checkout from before the build wrote it; the one already deployed stays.
    private const string Manifest = "ffx-ue5-bridge.manifest.json";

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
        string deployed = paths.DeployedModDir;
        Directory.CreateDirectory(deployed);
        foreach (string file in BuildOutputs)
            File.Copy(Path.Combine(checkout.ModBuildDir, file), Path.Combine(deployed, file), overwrite: true);

        string manifest = Path.Combine(checkout.ModBuildDir, Manifest);
        if (File.Exists(manifest)) File.Copy(manifest, Path.Combine(deployed, Manifest), overwrite: true);
        log.Info($"deployed the mod from {checkout.Root}");
    }
}
