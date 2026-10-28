using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace FfxGameHarness;

// Bot: A repeatable run: where FFX must start, the steps that drive it (one-key objects, see ScenarioRunner), and the
// checks over the recording.
internal sealed record Scenario(string Name, string? StartLevel, (int Room, int Entrance)? StartWarp,
                                IReadOnlyList<JsonObject> Steps, IReadOnlyList<string> Checks)
{
    public static Scenario Load(string path)
    {
        if (!File.Exists(path)) throw new HarnessException($"no scenario at {path}");

        try
        {
            JsonObject root = JsonNode.Parse(File.ReadAllText(path))?.AsObject()
                           ?? throw new HarnessException($"{path} isn't a JSON object");

            JsonObject? start = root["start"]?.AsObject();
            JsonObject? warp  = start?["warp"]?.AsObject();

            return new Scenario(
                Path.GetFileNameWithoutExtension(path),
                HarnessParams.OptStr(start, "level"),
                warp == null ? null : (HarnessParams.Int(warp, "room"), HarnessParams.Int(warp, "entrance")),
                root["steps"] is { } steps ? HarnessParams.List(steps, "steps").Select(AsStep).ToList() : [],
                HarnessParams.StrArray(root, "checks"));
        }
        catch (Exception ex) when (ex is JsonException or InvalidOperationException)
        {
            throw new HarnessException($"{path} isn't a valid scenario: {ex.Message}");
        }
    }

    public static Scenario Observe(uint ticks, IReadOnlyList<string> checks)
        => new($"observe-{ticks}", null, null, [new JsonObject { ["wait_ticks"] = (int)ticks }], checks);

    private static JsonObject AsStep(JsonNode? node)
    {
        if (node is JsonObject step && step.Count == 1) return step;
        throw new HarnessException($"a step must be an object with one key, got {node?.ToJsonString() ?? "null"}");
    }
}
