using System;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;

using ModelContextProtocol.Server;

namespace FfxGameHarness;

// Bot: Serves the daemon's methods as MCP tools over stdio, holding the session's standing connection. The tools follow
// the catalog of whichever daemon answers, so a harness build reaches open sessions with no reconnect; only a change to
// this server's own code (Mcp/, Protocol/) needs one.
internal static class McpHost
{
    private static readonly TimeSpan FirstCatalogWait = TimeSpan.FromSeconds(15);

    public static async Task<int> RunAsync(string[] args)
    {
        HostApplicationBuilder builder = Host.CreateApplicationBuilder(args);
        builder.Logging.ClearProviders();
        builder.Logging.AddConsole(o => o.LogToStandardErrorThreshold = LogLevel.Trace);

        var client = new HarnessClient($"agent pid {Environment.ProcessId} in {Environment.CurrentDirectory}");
        var tools  = new McpServerPrimitiveCollection<McpServerTool>();
        var sync   = new ToolCatalogSync(client, tools);

        builder.Services
            .AddMcpServer(o =>
            {
                o.ServerInfo         = new() { Name = "ffx-game-harness", Version = "0.2.0" };
                o.ServerInstructions = File.ReadAllText(Path.Combine(AppContext.BaseDirectory, "instructions.md"));
                o.ToolCollection     = tools;
                o.Capabilities       = new() { Tools = new() { ListChanged = true } };
            })
            .WithStdioServerTransport();

        using var stopping = new CancellationTokenSource();
        Task presence = new HarnessPresence(client, sync.OnCatalogSeenAsync).RunAsync(stopping.Token);

        // Bot: Claude Code lists tools right after connecting; waiting for the first catalog has them there. Without a
        // daemon the list starts empty and fills, with a list_changed, once one answers.
        await Task.WhenAny(sync.Loaded, Task.Delay(FirstCatalogWait));

        await builder.Build().RunAsync();
        await stopping.CancelAsync();
        await presence;
        return 0;
    }
}
