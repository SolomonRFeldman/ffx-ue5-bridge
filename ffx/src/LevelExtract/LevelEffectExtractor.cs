using System;
using System.Collections.Generic;
using System.Diagnostics;

using Fahrenheit;

namespace FfxUe5;

internal sealed record ExtractedLevelEffect(FpEntryPlacement Placement, ulong Definition, ushort Reach, string Kind, string[] Models);

// Bot: A level's effect entries with their definition keys and authored placement, for the editor's proxies,
// read from the level's map file so any room works with FFX booted. The reach of each definition needs every level,
// so the level effect catalog is read on the first extraction.
internal sealed class LevelEffectExtractor
{
    private readonly FhLogger _logger;
    private readonly LevelEffectKeyReader _reader = new();
    private LevelEffectCatalog? _catalog;

    public LevelEffectExtractor(FhLogger logger)
    {
        _logger = logger;
    }

    public IReadOnlyList<ExtractedLevelEffect> Extract(string clusterPath)
    {
        string level = LevelOf(clusterPath);
        _catalog ??= ReadCatalog();

        // Bot: The catalog leaves out levels with no fp entries.
        if (_catalog.LevelOf(level) is not LevelEffects levelEffects) return Array.Empty<ExtractedLevelEffect>();

        var effects = new List<ExtractedLevelEffect>(levelEffects.DefinitionByEntry.Length);
        for (int entry = 0; entry < levelEffects.DefinitionByEntry.Length; entry++)
        {
            ulong definition = levelEffects.DefinitionByEntry[entry];
            effects.Add(new ExtractedLevelEffect(levelEffects.PlacementByEntry[entry], definition, (ushort)_catalog.ReachOf(definition),
                                                 levelEffects.KindByDefinition[definition], levelEffects.ModelsByEntry[entry]));
        }
        return effects;
    }

    private LevelEffectCatalog ReadCatalog()
    {
        var timer = Stopwatch.StartNew();
        LevelEffectCatalog catalog = LevelEffectCatalogReader.Read(_reader);
        _logger.Info($"[level-extract] level effect catalog: {catalog.Levels.Count} levels, {catalog.Definitions.Count} definitions, read in {timer.ElapsedMilliseconds} ms");
        foreach (string unresolved in catalog.Unresolved) _logger.Error($"[level-extract] level effect catalog: {unresolved}");
        return catalog;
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
