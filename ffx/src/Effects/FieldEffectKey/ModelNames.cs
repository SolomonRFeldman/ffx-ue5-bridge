using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;

using Fahrenheit.FFX.Ids;

namespace FfxUe5;

// Bot: Names FFX model ids (party, monster, NPC, summon, weapon, object, skeleton) from Fahrenheit's id tables. Each
// id carries a numbered alias (f001) and usually a file name (chr_savesphere001); the file name wins.
internal static class ModelNames
{
    private static readonly Dictionary<int, string> NamesById = BuildNames();

    // Bot: "0x5001" for an id no table names.
    public static string Of(int modelId) => NamesById.GetValueOrDefault(modelId) ?? $"0x{modelId:x4}";

    private static Dictionary<int, string> BuildNames()
        => new[] { typeof(PcModelId), typeof(MonsterId), typeof(NpcId), typeof(SummonId), typeof(WeaponId), typeof(ObjectId), typeof(SkeletonId) }
           .SelectMany(table => table.GetFields(BindingFlags.Public | BindingFlags.Static))
           .Where(field => field.IsLiteral && field.FieldType == typeof(int))
           .GroupBy(field => (int)field.GetRawConstantValue()!)
           .ToDictionary(group => group.Key,
                         group => group.Select(field => field.Name)
                                       .OrderByDescending(name => name.StartsWith("chr_", StringComparison.Ordinal))
                                       .First());
}
