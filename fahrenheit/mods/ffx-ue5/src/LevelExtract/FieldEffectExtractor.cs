using System;
using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

internal sealed record ExtractedFieldEffect(FieldParticleEntry Entry, ulong Definition, ushort Reach, string Kind);

// Bot: The loaded room's field effect entries with their definition keys, for the editor's proxies.
// Only the room FFX has loaded can be read, so a cluster from another room yields none.
internal sealed class FieldEffectExtractor
{
    private readonly FhLogger _logger;

    public FieldEffectExtractor(FhLogger logger)
    {
        _logger = logger;
    }

    public IReadOnlyList<ExtractedFieldEffect> Extract(string clusterPath)
    {
        string level = SceneIdentitySource.ReadLevelName();
        if (level.Length == 0 || !string.Equals(LevelOf(clusterPath), level, StringComparison.OrdinalIgnoreCase))
        {
            _logger.Warning($"[level-extract] {clusterPath} is not the loaded room ({level}); no field effects extracted.");
            return Array.Empty<ExtractedFieldEffect>();
        }

        int entryCount = FieldParticleTable.EntryCount;
        if (entryCount == 0) return Array.Empty<ExtractedFieldEffect>();

        if (!FfxFieldEffectDefinitions.TryGetEntries(level, out ulong[] definitionByEntry)
            || definitionByEntry.Length != entryCount)
        {
            _logger.Error($"[level-extract] {level} runs {entryCount} field effects with no matching definition table; none extracted.");
            return Array.Empty<ExtractedFieldEffect>();
        }

        var effects = new List<ExtractedFieldEffect>(entryCount);
        for (int entry = 0; entry < entryCount; entry++)
        {
            ulong definition = definitionByEntry[entry];
            (string kind, ushort reach) = FfxFieldEffectDefinitions.Describe(definition);
            effects.Add(new ExtractedFieldEffect(FieldParticleTable.ReadEntry(entry), definition, reach, kind));
        }
        return effects;
    }

    // Bot: "/ffx_data/gamedata/ps3data/btlmap/bsil/bsil05_a/mdl/d3d11/bsil05_a.dae.phyre" -> "btlmap/bsil/bsil05_a",
    // as FFXLevelProxyImporter names the proxies' level.
    private static string LevelOf(string clusterPath)
    {
        const string AssetRoot = "/ffx_data/gamedata/ps3data/";
        const string ModelFolder = "/mdl/d3d11";
        string folder = clusterPath[..Math.Max(clusterPath.LastIndexOf('/'), 0)];
        if (folder.EndsWith(ModelFolder, StringComparison.OrdinalIgnoreCase)) folder = folder[..^ModelFolder.Length];
        return folder.StartsWith(AssetRoot, StringComparison.OrdinalIgnoreCase) ? folder[AssetRoot.Length..] : folder;
    }
}
