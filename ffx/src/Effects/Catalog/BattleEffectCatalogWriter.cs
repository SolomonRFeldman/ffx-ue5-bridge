using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;

namespace FfxUe5;

// Bot: Writes the battle effect catalog as the JSON the editor's FFX Effects tab reads (FFXBattleEffectCatalog).
// Models are by model id; roles and origins by their enum names.
internal static class BattleEffectCatalogWriter
{
    public const int Version = 2;

    public static void Write(string path, BattleEffectCatalog catalog)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        using FileStream stream = File.Create(path);
        using var json = new Utf8JsonWriter(stream, new JsonWriterOptions { Indented = true });

        json.WriteStartObject();
        json.WriteNumber("version", Version);

        json.WriteStartArray("everyModel");
        foreach (CatalogEffect effect in catalog.EveryModel) WriteEffect(json, effect, drawsPerTarget: false);
        json.WriteEndArray();

        json.WriteStartArray("models");
        foreach (CatalogModel model in catalog.Models)
        {
            json.WriteStartObject();
            json.WriteNumber("modelId", model.ModelId);
            json.WriteString("group", model.Group);
            WriteStrings(json, "names", model.Names);
            json.WriteStartArray("effects");
            foreach (CatalogEffect effect in model.Effects.OrderBy(e => e.EffNo).ThenBy(e => e.Role)) WriteEffect(json, effect, model.DrawsPerTarget.Contains(effect.EffNo));
            json.WriteEndArray();
            json.WriteEndObject();
        }
        json.WriteEndArray();

        json.WriteStartArray("battleCommon");
        foreach (CatalogCommonEffect effect in catalog.BattleCommon)
        {
            json.WriteStartObject();
            json.WriteNumber("effNo", effect.EffNo);
            WriteStrings(json, "names", effect.Names);
            json.WriteBoolean("drawsPerTarget", effect.DrawsPerTarget);
            json.WriteEndObject();
        }
        json.WriteEndArray();

        WriteStrings(json, "unresolved", catalog.Unresolved);
        json.WriteEndObject();
    }

    private static void WriteEffect(Utf8JsonWriter json, CatalogEffect effect, bool drawsPerTarget)
    {
        json.WriteStartObject();
        json.WriteString("role", effect.Role.ToString());
        json.WriteNumber("effNo", effect.EffNo);
        json.WriteString("origin", effect.Origin.ToString());
        json.WriteString("name", effect.Name);
        WriteStrings(json, "playedBy", effect.PlayedBy);
        json.WriteBoolean("drawsPerTarget", drawsPerTarget);
        json.WriteEndObject();
    }

    private static void WriteStrings(Utf8JsonWriter json, string name, IEnumerable<string> values)
    {
        json.WriteStartArray(name);
        foreach (string value in values) json.WriteStringValue(value);
        json.WriteEndArray();
    }
}
