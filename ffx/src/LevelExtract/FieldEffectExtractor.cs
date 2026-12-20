using System;
using System.Collections.Generic;
using System.Diagnostics;

using Fahrenheit;

namespace FfxUe5;

internal sealed record ExtractedFieldEffect(FpEntryPlacement Placement, ulong Definition, ushort Reach, string Kind, string[] Models);

// Bot: A level's field effect entries with their definition keys and authored placement, for the editor's proxies,
// read from the level's map file so any room works with FFX booted. The reach of each definition needs every level,
// so the field effect catalog is read on the first extraction.
internal sealed class FieldEffectExtractor
{
    private readonly FhLogger _logger;
    private readonly FieldEffectKeyReader _reader = new();
    private FieldEffectCatalog? _catalog;

    public FieldEffectExtractor(FhLogger logger)
    {
        _logger = logger;
    }

    public IReadOnlyList<ExtractedFieldEffect> Extract(string clusterPath)
    {
        string level = LevelOf(clusterPath);
        _catalog ??= ReadCatalog();

        // Bot: The catalog leaves out levels with no fp entries.
        if (_catalog.LevelOf(level) is not LevelFieldEffects levelEffects) return Array.Empty<ExtractedFieldEffect>();

        var effects = new List<ExtractedFieldEffect>(levelEffects.DefinitionByEntry.Length);
        for (int entry = 0; entry < levelEffects.DefinitionByEntry.Length; entry++)
        {
            ulong definition = levelEffects.DefinitionByEntry[entry];
            effects.Add(new ExtractedFieldEffect(levelEffects.PlacementByEntry[entry], definition, (ushort)_catalog.ReachOf(definition),
                                                 levelEffects.KindByDefinition[definition], levelEffects.ModelsByEntry[entry]));
        }
        return effects;
    }

    private FieldEffectCatalog ReadCatalog()
    {
        var timer = Stopwatch.StartNew();
        FieldEffectCatalog catalog = FieldEffectCatalogReader.Read(_reader);
        _logger.Info($"[level-extract] field effect catalog: {catalog.Levels.Count} levels, {catalog.Definitions.Count} definitions, read in {timer.ElapsedMilliseconds} ms");
        foreach (string unresolved in catalog.Unresolved) _logger.Error($"[level-extract] field effect catalog: {unresolved}");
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
