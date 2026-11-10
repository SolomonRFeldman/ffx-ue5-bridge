using System;
using System.Linq;
using System.Text.Json.Nodes;

namespace FfxGameHarness;

// Bot: Typed reads of a request's parameters; a missing or mistyped required one is the caller's error.
internal static class HarnessParams
{
    public static string Str(JsonObject? p, string name) => Value<string>(p?[name], name);

    public static string? OptStr(JsonObject? p, string name) => p?[name] is { } node ? As<string>(node, name) : null;

    public static int Int(JsonObject? p, string name, int fallback) => p?[name] is { } node ? As<int>(node, name) : fallback;

    public static int Int(JsonObject? p, string name) => Value<int>(p?[name], name);

    public static uint UInt(JsonObject? p, string name, uint fallback) => p?[name] is { } node ? Count(node, name) : fallback;

    public static uint UInt(JsonObject? p, string name) => Count(p?[name] ?? throw new HarnessException($"missing parameter '{name}'"), name);

    private static uint Count(JsonNode node, string name)
    {
        int count = As<int>(node, name);
        return count >= 0 ? (uint)count : throw new HarnessException($"parameter '{name}' can't be negative, got {count}");
    }

    public static float Float(JsonObject? p, string name) => Value<float>(p?[name], name);

    public static double Double(JsonObject? p, string name) => Value<double>(p?[name], name);

    public static float Float(JsonObject? p, string name, float fallback) => p?[name] is { } node ? As<float>(node, name) : fallback;

    public static bool Bool(JsonObject? p, string name, bool fallback) => p?[name] is { } node ? As<bool>(node, name) : fallback;

    public static string[] StrArray(JsonObject? p, string name)
        => p?[name] is { } node ? List(node, name).Select(n => Value<string>(n, name)).ToArray() : [];

    public static JsonArray List(JsonNode node, string name)
        => node as JsonArray ?? throw new HarnessException($"parameter '{name}' must be a list, not {node.ToJsonString()}");

    public static PadSticks Sticks(JsonObject? p) => new(
        Float(p, "left_x", 0), Float(p, "left_y", 0), Float(p, "right_x", 0), Float(p, "right_y", 0));

    // Bot: A required value, such as a scenario step's bare value ("wait_ticks": 30).
    public static T Value<T>(JsonNode? node, string name)
        => node is null ? throw new HarnessException($"missing parameter '{name}'") : As<T>(node, name);

    private static T As<T>(JsonNode node, string name)
    {
        try
        {
            return node.GetValue<T>();
        }
        catch (Exception ex) when (ex is InvalidOperationException or FormatException or OverflowException)
        {
            throw new HarnessException($"parameter '{name}' must be a {typeof(T).Name}, not {node.ToJsonString()}");
        }
    }
}
