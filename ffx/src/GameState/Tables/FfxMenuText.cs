using System;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using Fahrenheit;

namespace FfxUe5;

// Bot: Turns FFX-encoded menu text into strings.
internal static unsafe partial class FfxMenuText
{
    public static string Decode(byte* text) => Decode(MemoryMarshal.CreateReadOnlySpanFromNullTerminated(text));

    public static string Decode(ReadOnlySpan<byte> source)
    {
        var decoded = new byte[FhEncoding.compute_decode_buffer_size(source)];
        return Encoding.UTF8.GetString(decoded, 0, FhEncoding.decode(source, decoded));
    }

    public static string Label(byte* text) => StripOps(Decode(text));

    // Bot: Keeps the lines apart, as a description has several.
    public static string Lines(byte* text) => StripOps(ApartLines(Decode(text)));

    public static string ApartLines(string decoded) => decoded.Replace("{LF}", "\n");

    public static string StripOps(string decoded) => Op().Replace(decoded, "").Trim();

    [GeneratedRegex(@"\{[A-Z_]+(:[0-9A-F]{2})*\}")]
    private static partial Regex Op();
}
