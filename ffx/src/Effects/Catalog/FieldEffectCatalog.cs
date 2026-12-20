using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace FfxUe5;

// Bot: A field effect definition across every level: its kind label, the levels it appears in, and the levels where
// an event script attaches it to each model.
internal sealed record CatalogFieldEffect(ulong Definition, string Kind, SortedSet<string> Levels)
{
    public int Reach => Levels.Count;

    public Dictionary<string, SortedSet<string>> LevelsByModel { get; } = new(StringComparer.Ordinal);
}

// Bot: Every room's and battle map's field effects: each level's entries by definition, and each definition with
// its kind and reach. Unresolved lists the levels whose fp data could not be read.
internal sealed record FieldEffectCatalog(
    IReadOnlyList<LevelFieldEffects> Levels,
    IReadOnlyDictionary<ulong, CatalogFieldEffect> Definitions,
    IReadOnlyList<string> Unresolved)
{
    public int ReachOf(ulong definition) => Definitions[definition].Reach;

    public LevelFieldEffects? LevelOf(string level) => Levels.FirstOrDefault(effects => string.Equals(effects.Level, level, StringComparison.OrdinalIgnoreCase));
}

// Bot: Reads the catalog from every map file in FFX's CD file name table (rooms under map/, battle maps under
// btlmap/, both MAP1). Game thread.
internal static partial class FieldEffectCatalogReader
{
    [GeneratedRegex(@"^host0:/ffx/master/jppc/((?:map|btlmap)/[^/]+/[^/]+)/bin/mapout\.vpa$", RegexOptions.IgnoreCase)]
    private static partial Regex MapFile();

    public static FieldEffectCatalog Read(FieldEffectKeyReader reader)
    {
        var levels = new List<LevelFieldEffects>();
        var definitions = new Dictionary<ulong, CatalogFieldEffect>();
        var unresolved = new List<string>();
        List<string> cdFileNames = CdFileNames.All();
        Dictionary<string, List<string>> eventFilesByRoom = FieldEffectAttachmentReader.EventFilesByRoom(cdFileNames);

        foreach (string level in Levels(cdFileNames))
        {
            LevelFieldEffects? effects;
            try
            {
                effects = reader.Read(level);
            }
            catch (Exception ex)
            {
                unresolved.Add($"{level}: {ex.Message}");
                continue;
            }
            // Bot: An empty CD slot (CdFiles.Read) or a map file with no fp section.
            if (effects == null || effects.DefinitionByEntry.Length == 0) continue;

            if (eventFilesByRoom.TryGetValue(RoomOf(level), out List<string>? eventFiles))
            {
                try
                {
                    effects = effects with { ModelsByEntry = ModelsByEntry(effects.PlacementByEntry, eventFiles) };
                }
                catch (Exception ex)
                {
                    unresolved.Add($"{level} event scripts, so its effects name no model: {ex.Message}");
                }
            }

            levels.Add(effects);
            foreach ((ulong definition, string kind) in effects.KindByDefinition)
            {
                if (!definitions.TryGetValue(definition, out CatalogFieldEffect? effect))
                    definitions[definition] = effect = new CatalogFieldEffect(definition, kind, new SortedSet<string>(StringComparer.Ordinal));
                effect.Levels.Add(level);
            }
            for (int entry = 0; entry < effects.DefinitionByEntry.Length; entry++)
            {
                CatalogFieldEffect effect = definitions[effects.DefinitionByEntry[entry]];
                foreach (string model in effects.ModelsByEntry[entry])
                {
                    if (!effect.LevelsByModel.TryGetValue(model, out SortedSet<string>? modelLevels))
                        effect.LevelsByModel[model] = modelLevels = new SortedSet<string>(StringComparer.Ordinal);
                    modelLevels.Add(level);
                }
            }
        }
        return new FieldEffectCatalog(levels, definitions, unresolved);
    }

    // Bot: For each entry, the models the event files attach it to: an attachment names an fp id, and FFX attaches
    // the first entry with that id.
    private static string[][] ModelsByEntry(FpEntryPlacement[] placements, List<string> eventFiles)
    {
        var models = placements.Select(_ => new SortedSet<string>(StringComparer.Ordinal)).ToArray();
        foreach (string eventFile in eventFiles)
        {
            foreach (FieldEffectAttachment attachment in FieldEffectAttachmentReader.Read(eventFile) ?? [])
            {
                int entry = Array.FindIndex(placements, placement => placement.ScriptId == (ushort)attachment.FpId);
                if (entry >= 0) models[entry].Add(ModelNames.Of(attachment.ModelId));
            }
        }
        return models.Select(set => set.ToArray()).ToArray();
    }

    // Bot: "map/bsil/bsil05" -> "bsil05".
    private static string RoomOf(string level) => level[(level.LastIndexOf('/') + 1)..];

    private static IEnumerable<string> Levels(IEnumerable<string> cdFileNames) => cdFileNames
        .Select(name => MapFile().Match(name))
        .Where(match => match.Success)
        .Select(match => match.Groups[1].Value)
        .Distinct(StringComparer.OrdinalIgnoreCase)
        .Order(StringComparer.Ordinal);
}

// Bot: Writes the field effect catalog as JSON: levels with their entries' definitions (16 hex digits, as rules
// name them) and the models each entry is attached to, and definitions with kind, reach, levels and the number of
// levels attaching them to each model.
internal static class FieldEffectCatalogWriter
{
    public const int Version = 2;

    public static void Write(string path, FieldEffectCatalog catalog)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        using FileStream stream = File.Create(path);
        using var json = new Utf8JsonWriter(stream, new JsonWriterOptions { Indented = true });

        json.WriteStartObject();
        json.WriteNumber("version", Version);

        json.WriteStartArray("levels");
        foreach (LevelFieldEffects level in catalog.Levels)
        {
            json.WriteStartObject();
            json.WriteString("level", level.Level);
            json.WriteStartArray("entries");
            foreach (ulong definition in level.DefinitionByEntry) json.WriteStringValue(Hex(definition));
            json.WriteEndArray();
            json.WriteStartArray("models");
            foreach (string[] models in level.ModelsByEntry)
            {
                json.WriteStartArray();
                foreach (string model in models) json.WriteStringValue(model);
                json.WriteEndArray();
            }
            json.WriteEndArray();
            json.WriteEndObject();
        }
        json.WriteEndArray();

        json.WriteStartArray("definitions");
        foreach (CatalogFieldEffect effect in catalog.Definitions.Values.OrderBy(e => e.Definition))
        {
            json.WriteStartObject();
            json.WriteString("definition", Hex(effect.Definition));
            json.WriteString("kind", effect.Kind);
            json.WriteNumber("reach", effect.Reach);
            json.WriteStartArray("levels");
            foreach (string level in effect.Levels) json.WriteStringValue(level);
            json.WriteEndArray();
            json.WriteStartArray("models");
            foreach ((string model, SortedSet<string> modelLevels) in effect.LevelsByModel.OrderByDescending(pair => pair.Value.Count))
            {
                json.WriteStartObject();
                json.WriteString("model", model);
                json.WriteNumber("levels", modelLevels.Count);
                json.WriteEndObject();
            }
            json.WriteEndArray();
            json.WriteEndObject();
        }
        json.WriteEndArray();

        json.WriteStartArray("unresolved");
        foreach (string level in catalog.Unresolved) json.WriteStringValue(level);
        json.WriteEndArray();
        json.WriteEndObject();
    }

    private static string Hex(ulong definition) => definition.ToString("x16");
}
