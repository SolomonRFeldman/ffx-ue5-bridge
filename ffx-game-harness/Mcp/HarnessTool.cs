using System;
using System.Collections.Generic;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading;
using System.Threading.Tasks;

using ModelContextProtocol;
using ModelContextProtocol.Protocol;
using ModelContextProtocol.Server;

namespace FfxGameHarness;

// Bot: One daemon method as an MCP tool. A call reports progress while it runs, so a long one (start_ue5,
// wait_for_harness) never trips Claude Code's idle timeout.
internal sealed class HarnessTool(CatalogMethod method, HarnessClient client) : McpServerTool
{
    private static readonly TimeSpan Heartbeat = TimeSpan.FromSeconds(30);

    public override Tool ProtocolTool { get; } = new()
    {
        Name        = method.Name,
        Description = method.Description,
        InputSchema = JsonSerializer.SerializeToElement(method.InputSchema),
        Annotations = new ToolAnnotations
        {
            ReadOnlyHint    = method.ReadOnly ? true : null,
            DestructiveHint = method.Destructive ? true : null,
        },
    };

    public override IReadOnlyList<object> Metadata => [];

    public override async ValueTask<CallToolResult> InvokeAsync(RequestContext<CallToolRequestParams> request, CancellationToken ct)
    {
        JsonObject? arguments = request.Params?.Arguments is { } given ? JsonSerializer.SerializeToNode(given)?.AsObject() : null;

        using var running = CancellationTokenSource.CreateLinkedTokenSource(ct);
        Task heartbeat = request.Params?.ProgressToken is { } token ? BeatAsync(request.Server, token, running.Token) : Task.CompletedTask;
        try
        {
            JsonNode? result = await client.CallAsync(method.Name, arguments, ct);
            return Text(result?.ToJsonString() ?? "null", isError: false);
        }
        catch (HarnessException ex)
        {
            return Text(ex.Message, isError: true);
        }
        finally
        {
            await running.CancelAsync();
            await heartbeat;
        }
    }

    private async Task BeatAsync(McpServer server, ProgressToken token, CancellationToken ct)
    {
        using var timer = new PeriodicTimer(Heartbeat);
        int beats = 0;
        try
        {
            while (await timer.WaitForNextTickAsync(ct))
            {
                beats++;
                await server.NotifyProgressAsync(token, new ProgressNotificationValue
                {
                    Progress = beats,
                    Message  = $"{method.Name} still running after {beats * Heartbeat.TotalSeconds:0}s",
                }, cancellationToken: ct);
            }
        }
        catch (OperationCanceledException) { }
    }

    private static CallToolResult Text(string text, bool isError) => new()
    {
        Content = [new TextContentBlock { Text = text }],
        IsError = isError,
    };
}
