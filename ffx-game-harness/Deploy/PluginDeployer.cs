using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace FfxGameHarness;

// Bot: Mirrors a checkout's plugin (Source, Shaders, FFXBridge.uplugin) into the UE5 project as AGENTS.md's deploy does,
// copying the files that differ and deleting deployed files the checkout doesn't have. Intermediate is cleared when the
// file set or a header changes, AGENTS.md's moved files and removed UPROPERTYs, which UBT would otherwise build stale:
// the deploying agent can't know what another checkout's deploy changed.
internal sealed class PluginDeployer(DaemonLog log)
{
    private const string Descriptor = "FFXBridge.uplugin";

    private static readonly string[] Folders = ["Source", "Shaders"];

    public string SourceHash(Checkout checkout)
    {
        RequireDescriptor(checkout);
        return ContentHash.Of(checkout.PluginDir, Files(checkout.PluginDir));
    }

    public void Deploy(Checkout checkout, string deployedDir)
    {
        RequireDescriptor(checkout);

        HashSet<string> source   = Files(checkout.PluginDir);
        HashSet<string> deployed = Files(deployedDir);
        List<string> changed = source.Where(f => !SameBytes(Path.Combine(checkout.PluginDir, f), Path.Combine(deployedDir, f))).ToList();
        if (!source.SetEquals(deployed) || changed.Any(f => f.EndsWith(".h", StringComparison.OrdinalIgnoreCase))) ClearIntermediate(deployedDir);

        foreach (string file in changed)
        {
            string target = Path.Combine(deployedDir, file);
            Directory.CreateDirectory(Path.GetDirectoryName(target)!);
            File.Copy(Path.Combine(checkout.PluginDir, file), target, overwrite: true);
            // Bot: File.Copy keeps the source's write time, and UBT recompiles only sources newer than their objects.
            File.SetLastWriteTimeUtc(target, DateTime.UtcNow);
        }

        List<string> removed = deployed.Where(f => !source.Contains(f)).ToList();
        foreach (string file in removed)
            File.Delete(Path.Combine(deployedDir, file));

        log.Info($"deployed the plugin from {checkout.Root}: {changed.Count} copied, {removed.Count} deleted");
    }

    private static void RequireDescriptor(Checkout checkout)
    {
        if (!File.Exists(Path.Combine(checkout.PluginDir, Descriptor))) throw new HarnessException($"{checkout.PluginDir} has no {Descriptor}");
    }

    private void ClearIntermediate(string deployedDir)
    {
        string intermediate = Path.Combine(deployedDir, "Intermediate");
        if (!Directory.Exists(intermediate)) return;

        Directory.Delete(intermediate, recursive: true);
        log.Info($"cleared {intermediate}");
    }

    private static bool SameBytes(string a, string b)
        => File.Exists(b) && new FileInfo(a).Length == new FileInfo(b).Length && File.ReadAllBytes(a).AsSpan().SequenceEqual(File.ReadAllBytes(b));

    private static HashSet<string> Files(string pluginDir)
    {
        var files = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        if (File.Exists(Path.Combine(pluginDir, Descriptor))) files.Add(Descriptor);

        foreach (string folder in Folders.Select(f => Path.Combine(pluginDir, f)).Where(Directory.Exists))
        {
            foreach (string file in Directory.EnumerateFiles(folder, "*", SearchOption.AllDirectories))
                files.Add(Path.GetRelativePath(pluginDir, file));
        }
        return files;
    }
}
