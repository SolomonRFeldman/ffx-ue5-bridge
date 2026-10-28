using System;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace FfxGameHarness;

// Bot: The daemon's pipe protocol: one JSON request per line, one JSON reply per line.
internal static class HarnessProtocol
{
    public const string PipeName = "ffx-game-harness";

    public static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web)
    {
        PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower,
    };
}

internal sealed record HarnessRequest(string Method, JsonObject? Params);

internal sealed record HarnessReply(bool Ok, JsonNode? Result, string? Error)
{
    public static HarnessReply Success(object? result) => new(true, JsonSerializer.SerializeToNode(result, HarnessProtocol.Json), null);

    public static HarnessReply Failure(string error) => new(false, null, error);
}

// Bot: A failure the agent or user can act on; its message is the whole report.
public sealed class HarnessException(string message) : Exception(message);
