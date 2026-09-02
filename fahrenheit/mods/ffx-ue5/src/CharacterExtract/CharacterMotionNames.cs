using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text.RegularExpressions;

using Fahrenheit.FFX.Ids;

namespace FfxUe5;

// Bot: Names global motion ids (model << 16 | sequence id) from Fahrenheit's CharacterMotionId table.
// Each id carries an alias per character name (tidu_stand, c001_stand); the model-numbered one wins.
internal static partial class CharacterMotionNames
{
    private static readonly Dictionary<int, string> NamesById = BuildNames();

    public static int GlobalId(short modelId, ushort sequenceId) => (ushort)modelId << 16 | sequenceId;

    public static string? Find(int globalId) => NamesById.GetValueOrDefault(globalId);

    // Bot: One "0x{global id:X8}	{name}" line per motion, for UE5 to name dumped clips by.
    public static void WriteTable(string path)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        File.WriteAllLines(path, NamesById.OrderBy(entry => entry.Key).Select(entry => $"0x{entry.Key:X8}	{entry.Value}"));
    }

    private static Dictionary<int, string> BuildNames()
        => typeof(CharacterMotionId)
           .GetFields(BindingFlags.Public | BindingFlags.Static)
           .Where(field => field.IsLiteral && field.FieldType == typeof(int))
           .GroupBy(field => (int)field.GetRawConstantValue()!)
           .ToDictionary(group => group.Key,
                         group => group.Select(field => field.Name)
                                       .OrderByDescending(name => ModelNumbered().IsMatch(name))
                                       .First());

    [GeneratedRegex(@"^[a-z]\d{3}_")]
    private static partial Regex ModelNumbered();
}
