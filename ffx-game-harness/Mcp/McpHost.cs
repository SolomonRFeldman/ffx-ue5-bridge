using System;
using System.IO;
using System.Threading.Tasks;

using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;

namespace FfxGameHarness;

// Bot: Serves HarnessTools over stdio. The instructions are the loop procedure, sent to every agent that connects.
internal static class McpHost
{
    public static async Task<int> RunAsync(string[] args)
    {
        HostApplicationBuilder builder = Host.CreateApplicationBuilder(args);
        builder.Logging.ClearProviders();
        builder.Logging.AddConsole(o => o.LogToStandardErrorThreshold = LogLevel.Trace);

        builder.Services.AddSingleton(new HarnessClient($"agent pid {Environment.ProcessId} in {Environment.CurrentDirectory}"));
        builder.Services
            .AddMcpServer(o =>
            {
                o.ServerInfo         = new() { Name = "ffx-game-harness", Version = "0.1.0" };
                o.ServerInstructions = File.ReadAllText(Path.Combine(AppContext.BaseDirectory, "instructions.md"));
            })
            .WithStdioServerTransport()
            .WithTools<HarnessTools>();

        await builder.Build().RunAsync();
        return 0;
    }
}
