using System;
using System.Collections.Generic;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.Json.Serialization;

namespace FfxGameHarness;

// Bot: The daemon's pipe protocol: one JSON request per line, one JSON reply per line.
internal static class HarnessProtocol
{
    public static string PipeName => HarnessInstance.Qualify("ffx-game-harness");

    public static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web)
    {
        PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower,
        Converters           = { new JsonStringEnumConverter(JsonNamingPolicy.SnakeCaseLower) },
    };
}

// Bot: FFX_GAME_HARNESS_INSTANCE names a separate daemon, with its own pipe, mutex and run folder, for testing harness
// changes beside the one agents use. Unset is the real harness.
internal static class HarnessInstance
{
    public const string Variable = "FFX_GAME_HARNESS_INSTANCE";

    public static string? Name => Environment.GetEnvironmentVariable(Variable) is { Length: > 0 } name ? name : null;

    public static string Qualify(string name) => Name is { } instance ? $"{name}-{instance}" : name;
}

internal sealed record HarnessRequest(string Method, JsonObject? Params);

// Bot: Restarting means the daemon is moving onto a new build and didn't run the call; the client sends it again. Notice
// is news for the caller beside the answer, such as agents waiting on its lease.
internal sealed record HarnessReply(bool Ok, JsonNode? Result, string? Error, bool Restarting = false, string? Notice = null)
{
    public static HarnessReply Success(object? result) => new(true, JsonSerializer.SerializeToNode(result, HarnessProtocol.Json), null);

    public static HarnessReply Failure(string error) => new(false, null, error);

    public static HarnessReply Restart() => new(false, null, "the harness daemon is restarting onto a new build", Restarting: true);
}

// Bot: What a client learns from hello: which daemon answered, and the version of its method catalog.
internal sealed record HelloReply(int DaemonPid, string CatalogVersion);

// Bot: The methods an agent may call, as the daemon serves them; the MCP server turns each into a tool.
internal sealed record HarnessCatalog(string Version, IReadOnlyList<CatalogMethod> Methods);

internal sealed record CatalogMethod(string Name, string Description, JsonObject InputSchema, bool ReadOnly, bool Destructive);

// Bot: A failure the agent or user can act on; its message is the whole report.
public sealed class HarnessException(string message) : Exception(message);
