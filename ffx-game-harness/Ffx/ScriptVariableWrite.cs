using System;
using System.Globalization;

namespace FfxGameHarness;

// Bot: One script save variable to set, written "0xA9A:u8=1": the offset event scripts' var tables give it (FFX's
// save data + 0x1EC), its type, and the value.
internal sealed record ScriptVariableWrite(int Offset, int Width, uint Value)
{
    public const int StoryProgressOffset = 0xA00;

    public static ScriptVariableWrite StoryProgress(int value) => new(StoryProgressOffset, 2, Checked(value, "u16", "story_progress"));

    public static ScriptVariableWrite Parse(string text)
    {
        string[] offsetAndRest = text.Split(':', 2);
        string[] typeAndValue  = offsetAndRest.Length == 2 ? offsetAndRest[1].Split('=', 2) : [];
        if (typeAndValue.Length != 2 || !TryHex(offsetAndRest[0].Trim(), out int offset))
            throw new HarnessException($"'{text}' isn't a script variable write; write them like 0xA9A:u8=1 (offset:type=value, types u8 i8 u16 i16 u32 i32)");

        string type = typeAndValue[0].Trim().ToLowerInvariant();
        if (!long.TryParse(typeAndValue[1].Trim(), NumberStyles.Integer, CultureInfo.InvariantCulture, out long value))
            throw new HarnessException($"'{text}': '{typeAndValue[1]}' isn't a whole number");

        return new ScriptVariableWrite(offset, WidthOf(type, text), Checked(value, type, text));
    }

    private static int WidthOf(string type, string text) => type switch
    {
        "u8" or "i8"   => 1,
        "u16" or "i16" => 2,
        "u32" or "i32" => 4,
        _ => throw new HarnessException($"'{text}': type '{type}' isn't one of u8 i8 u16 i16 u32 i32"),
    };

    private static uint Checked(long value, string type, string text)
    {
        (long min, long max) = type switch
        {
            "u8"  => (0L, (long)byte.MaxValue),       "i8"  => ((long)sbyte.MinValue, (long)sbyte.MaxValue),
            "u16" => (0L, (long)ushort.MaxValue),     "i16" => ((long)short.MinValue, (long)short.MaxValue),
            "u32" => (0L, (long)uint.MaxValue),       _     => ((long)int.MinValue, (long)int.MaxValue),
        };
        if (value < min || value > max) throw new HarnessException($"'{text}': {value} doesn't fit {type} ({min} to {max})");
        return unchecked((uint)value);
    }

    private static bool TryHex(string text, out int offset)
    {
        string digits = text.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ? text[2..] : text;
        return int.TryParse(digits, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out offset);
    }
}
