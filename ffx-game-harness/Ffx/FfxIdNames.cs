global using T_XBtlId        = System.UInt32;
global using T_XBtlDbgFlagId = System.Int32;

using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Reflection;

using Fahrenheit.FFX.Ids;

namespace FfxGameHarness;

// Bot: Encounters and battle debug flags by Fahrenheit's names (ids/btl.cs, ids/btl_dbg.cs), with or without their
// BTL_ / BTL_DBG_ prefix and in any case; an encounter also takes its id in hex.
internal static class FfxIdNames
{
    private static readonly Dictionary<string, uint> Encounters = Constants<uint>(typeof(BtlId), "BTL_");
    private static readonly Dictionary<string, int> DebugFlags  = Constants<int>(typeof(BtlDbgFlagId), "BTL_DBG_");

    public static uint Encounter(string name)
    {
        string key = name.Trim();
        if (key.StartsWith("0x", StringComparison.OrdinalIgnoreCase)
            && uint.TryParse(key.AsSpan(2), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out uint id))
            return id;
        if (Encounters.TryGetValue(Normalise(key, "BTL_"), out id)) return id;

        string field = Normalise(key, "BTL_").Split('_')[0];
        string[] near = Encounters.Keys.Where(k => k.StartsWith(field, StringComparison.Ordinal)).Take(12).ToArray();
        throw new HarnessException(near.Length > 0
            ? $"no encounter '{name}'; {field} has {string.Join(", ", near)}"
            : $"no encounter '{name}'; names are Fahrenheit's BtlId (fahrenheit-src/src/core/ffx/ids/btl.cs), e.g. bsil05_00, or an id in hex");
    }

    public static int BattleDebugFlag(string name)
    {
        if (DebugFlags.TryGetValue(Normalise(name.Trim(), "BTL_DBG_"), out int flag)) return flag;
        throw new HarnessException($"no battle debug flag '{name}'; flags are {string.Join(", ", DebugFlags.Keys.Select(k => k.ToLowerInvariant()))}");
    }

    private static string Normalise(string name, string prefix)
    {
        string upper = name.ToUpperInvariant();
        return upper.StartsWith(prefix, StringComparison.Ordinal) ? upper[prefix.Length..] : upper;
    }

    private static Dictionary<string, T> Constants<T>(Type type, string prefix) =>
        type.GetFields(BindingFlags.Public | BindingFlags.Static)
            .Where(f => f.IsLiteral && f.Name.StartsWith(prefix, StringComparison.Ordinal))
            .ToDictionary(f => f.Name[prefix.Length..], f => (T)f.GetRawConstantValue()!, StringComparer.Ordinal);
}
