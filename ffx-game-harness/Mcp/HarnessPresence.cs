using System;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: The MCP server's standing connection to the daemon. A lease lives while one of its client's connections is open,
// so this keeps it for the session's life, reconnecting when the daemon restarts, and reports the catalog version of
// each daemon it reaches.
internal sealed class HarnessPresence(HarnessClient client, Func<string, CancellationToken, Task> catalogSeen)
{
    private static readonly TimeSpan Reconnect       = TimeSpan.FromMilliseconds(250);
    private static readonly TimeSpan AfterFailedStart = TimeSpan.FromSeconds(30);

    public async Task RunAsync(CancellationToken ct)
    {
        try
        {
            while (!ct.IsCancellationRequested)
            {
                TimeSpan wait = Reconnect;
                try
                {
                    await using HarnessPipe pipe = await client.ConnectAsync(ct);
                    await catalogSeen(pipe.Hello.CatalogVersion, ct);
                    await pipe.WaitClosedAsync(ct);
                }
                catch (HarnessException ex)
                {
                    Console.Error.WriteLine($"ffx-game-harness: {ex.Message}");
                    wait = AfterFailedStart;
                }
                catch (IOException) { }
                await Task.Delay(wait, ct);
            }
        }
        catch (OperationCanceledException) { }
    }
}
