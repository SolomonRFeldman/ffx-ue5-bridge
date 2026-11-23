using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace FfxGameHarness;

// Bot: The UE5 mods (plugins in the project's Mods folder, all off by default) one editor session enables, for both its
// build and its launch; the plugin manager and UBT enable the mods each one depends on with it.
internal sealed class Ue5ModSelection
{
    private readonly IReadOnlyList<string> _mods;

    private Ue5ModSelection(IReadOnlyList<string> mods) => _mods = mods;

    public static Ue5ModSelection Resolve(HarnessConfig config, IEnumerable<string> requested)
    {
        string modsDir = Path.Combine(Path.GetDirectoryName(config.Ue5Project)!, "Mods");
        List<string> mods = requested.Distinct(StringComparer.OrdinalIgnoreCase).Order(StringComparer.OrdinalIgnoreCase).ToList();

        List<string> missing = mods.Where(mod => !File.Exists(Path.Combine(modsDir, mod, $"{mod}.uplugin"))).ToList();
        if (missing.Count > 0) throw new HarnessException($"no UE5 mod {string.Join(", ", missing)} in {modsDir}");

        return new Ue5ModSelection(mods);
    }

    // Bot: Null with no mods, so the build identity of a session without mods is unchanged.
    public string? Key => _mods.Count > 0 ? string.Join(",", _mods) : null;

    public string BuildArgument => _mods.Count > 0 ? $" -EnablePlugin={string.Join("+", _mods)}" : "";

    public string EditorArgument => _mods.Count > 0 ? $" -EnablePlugins={string.Join(",", _mods)}" : "";
}
