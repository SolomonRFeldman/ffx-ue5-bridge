using System;

namespace FfxGameHarness;

// Bot: Names for FFX's encounter booster values, indexed as GameHarnessLayout.OffEncounterRate holds them.
internal static class EncounterRates
{
    private static readonly string[] Names = ["none", "normal", "tenfold"];

    public static int Count => Names.Length;

    public static string Name(byte value)
        => value < Names.Length ? Names[value] : throw new HarnessException($"FFX's encounter booster holds {value}, which isn't none, normal or tenfold");

    public static string Parse(string rate)
        => Array.Find(Names, n => n.Equals(rate, StringComparison.OrdinalIgnoreCase))
           ?? throw new HarnessException($"unknown encounter rate '{rate}'; rates are {string.Join(", ", Names)}");
}
