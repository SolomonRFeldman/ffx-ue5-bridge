using System;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

using ModelContextProtocol.Server;

namespace FfxGameHarness;

// Bot: Keeps the MCP server's tools equal to the daemon's catalog. Replacing them raises one tools/list_changed, which
// Claude Code answers by listing them again.
internal sealed class ToolCatalogSync(HarnessClient client, McpServerPrimitiveCollection<McpServerTool> tools)
{
    private readonly SemaphoreSlim             _gate   = new(1, 1);
    private readonly TaskCompletionSource      _loaded = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private string?                            _version;

    public Task Loaded => _loaded.Task;

    public async Task OnCatalogSeenAsync(string version, CancellationToken ct)
    {
        await _gate.WaitAsync(ct);
        try
        {
            if (version == _version) return;

            HarnessCatalog catalog = (await client.CallAsync("catalog", (object?)null, ct)).Deserialize<HarnessCatalog>(HarnessProtocol.Json)
                                  ?? throw new HarnessException("the daemon sent an empty catalog");
            using (tools.DeferChangedEvents())
            {
                tools.Clear();
                foreach (CatalogMethod method in catalog.Methods) tools.Add(new HarnessTool(method, client));
            }
            _version = catalog.Version;
            _loaded.TrySetResult();
            Console.Error.WriteLine($"ffx-game-harness: serving catalog {catalog.Version}, {catalog.Methods.Count} tools");
        }
        finally
        {
            _gate.Release();
        }
    }
}
