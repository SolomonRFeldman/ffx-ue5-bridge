using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace FfxUe5;

// Bot: Which commands play a spell, by the first of these that has one.
internal enum SpellGroup
{
    Commands,
    Items,
    Monsters,
    NoCommand,
}

// Bot: A command's name for a spell: from the group's commands, and whether it names the spell only as its second
// animation id (Command.anim_2, an alternate such as underwater).
internal readonly partial record struct SpellName(string Name, SpellGroup Group, bool Alternate)
{
    public bool IsPlaceholder => Name.Length == 0 || Placeholder().IsMatch(Name);

    public string Label => Alternate ? $"{Name} (alternate)" : Name;

    // Bot: Kernel names unused slots "Command NNN" or "-".
    [GeneratedRegex(@"^(Command \d+|-)$")]
    private static partial Regex Placeholder();
}

// Bot: One magic id: every command's name for it, and whether its magic DLL exists.
internal sealed record CatalogSpell(int MagicId, Dictionary<string, SpellName> NamesByName, SortedSet<SpellGroup> Groups, bool HasFile)
{
    public SpellGroup Group => Groups.Min;

    // Bot: Best first: its group's names before others, primary before alternate.
    public IEnumerable<string> Names => NamesByName.Values
        .OrderBy(name => name.Group).ThenBy(name => name.Alternate).ThenBy(name => name.Name, StringComparer.Ordinal)
        .Select(name => name.Label);

    public void AddName(SpellName name)
    {
        if (name.IsPlaceholder) return;
        if (!NamesByName.TryGetValue(name.Name, out SpellName known) || (name.Group, name.Alternate).CompareTo((known.Group, known.Alternate)) < 0)
            NamesByName[name.Name] = name;
    }
}

internal sealed record SpellCatalog(IReadOnlyList<CatalogSpell> Spells, IReadOnlyList<string> Unresolved);

// Bot: Reads every spell FFX can play: the magic ids its item, command and monster command files name, and the
// magicFiles/FFX/magic_NNNN.dll files (NNNN the magic id in decimal, FUN_009da320) no command names. Game thread.
internal static unsafe partial class SpellCatalogReader
{
    private const int NoSpellFile = 0;

    [GeneratedRegex(@"^magic_(\d{4})\.dll$", RegexOptions.IgnoreCase)]
    private static partial Regex MagicFile();

    public static SpellCatalog Read()
    {
        SortedSet<int> files = MagicFileIds();
        var spells = new SortedDictionary<int, CatalogSpell>();
        CatalogSpell SpellOf(int magicId)
        {
            if (!spells.TryGetValue(magicId, out CatalogSpell? spell))
                spells[magicId] = spell = new CatalogSpell(magicId, new Dictionary<string, SpellName>(StringComparer.Ordinal), [], files.Contains(magicId));
            return spell;
        }

        foreach (CommandTable table in CommandTable.WithSpells)
        {
            SpellGroup group = table == CommandTable.Items ? SpellGroup.Items : table == CommandTable.Commands ? SpellGroup.Commands : SpellGroup.Monsters;
            foreach (LoadedCommand command in CommandTables.All(table))
            {
                int primary = command.Data->anim_1, alternate = command.Data->anim_2;
                foreach (int magicId in new[] { primary, alternate }.Where(id => id != NoSpellFile).Distinct())
                {
                    CatalogSpell spell = SpellOf(magicId);
                    spell.Groups.Add(group);
                    spell.AddName(new SpellName(command.Name, group, Alternate: magicId != primary));
                }
            }
        }

        foreach (int magicId in files) SpellOf(magicId).Groups.Add(SpellGroup.NoCommand);

        List<string> unresolved = spells.Values
            .Where(spell => !spell.HasFile)
            .Select(spell => $"magic {spell.MagicId} ({string.Join(", ", spell.Names)}): commands name it but there is no magic_{spell.MagicId:D4}.dll")
            .ToList();
        return new SpellCatalog(spells.Values.ToList(), unresolved);
    }

    private static SortedSet<int> MagicFileIds()
    {
        string directory = Path.Join(Path.GetDirectoryName(Environment.ProcessPath), "magicFiles", "FFX");
        if (!Directory.Exists(directory)) throw new DirectoryNotFoundException($"FFX's magic files are not at {directory}");

        var ids = new SortedSet<int>();
        foreach (string file in Directory.EnumerateFiles(directory, "magic_*.dll"))
        {
            Match match = MagicFile().Match(Path.GetFileName(file));
            if (match.Success) ids.Add(int.Parse(match.Groups[1].Value));
        }
        return ids;
    }
}

// Bot: Writes the spell catalog as the JSON the editor's FFX Effects tab reads (FFXSpellCatalog): each magic id with
// its group, by the enum name, its command names and whether its DLL exists.
internal static class SpellCatalogWriter
{
    public const int Version = 1;

    public static void Write(string path, SpellCatalog catalog)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        using FileStream stream = File.Create(path);
        using var json = new Utf8JsonWriter(stream, new JsonWriterOptions { Indented = true });

        json.WriteStartObject();
        json.WriteNumber("version", Version);

        json.WriteStartArray("spells");
        foreach (CatalogSpell spell in catalog.Spells)
        {
            json.WriteStartObject();
            json.WriteNumber("magicId", spell.MagicId);
            json.WriteString("group", spell.Group.ToString());
            WriteStrings(json, "names", spell.Names);
            json.WriteBoolean("hasFile", spell.HasFile);
            json.WriteEndObject();
        }
        json.WriteEndArray();

        WriteStrings(json, "unresolved", catalog.Unresolved);
        json.WriteEndObject();
    }

    private static void WriteStrings(Utf8JsonWriter json, string name, IEnumerable<string> values)
    {
        json.WriteStartArray(name);
        foreach (string value in values) json.WriteStringValue(value);
        json.WriteEndArray();
    }
}
