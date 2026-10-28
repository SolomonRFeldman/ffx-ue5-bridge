using System;
using System.IO;
using System.IO.Pipes;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: One client's pipe. Its first request, hello, names it; when the pipe closes its call in flight is cancelled and
// its lease ends.
internal sealed class HarnessConnection(NamedPipeServerStream pipe, int number, HarnessRequestHandler handler, HarnessLease lease, DaemonLog log)
{
    public async Task RunAsync(CancellationToken ct)
    {
        string client = $"client #{number}";
        try
        {
            using var reader = new StreamReader(pipe);
            using var writer = new StreamWriter(pipe) { AutoFlush = true };

            Task<string?> nextLine = reader.ReadLineAsync(ct).AsTask();
            while (await nextLine is { } line)
            {
                HarnessRequest request = JsonSerializer.Deserialize<HarnessRequest>(line, HarnessProtocol.Json)
                                  ?? throw new IOException("empty request");
                if (request.Method == "hello")
                {
                    client = $"{HarnessParams.Str(request.Params, "client")} #{number}";
                    log.Info($"connected: {client}");
                }

                // Bot: A client waits for each reply, so the next read only ends early when it hangs up.
                nextLine = reader.ReadLineAsync(ct).AsTask();
                using var call = CancellationTokenSource.CreateLinkedTokenSource(ct);
                Task<HarnessReply> reply = handler.HandleAsync(client, request, call.Token);
                if (await Task.WhenAny(reply, nextLine) == nextLine) await call.CancelAsync();

                await writer.WriteLineAsync(JsonSerializer.Serialize(await reply, HarnessProtocol.Json));
            }
        }
        catch (Exception ex) when (ex is IOException or OperationCanceledException or JsonException or HarnessException)
        {
            log.Info($"{client} dropped: {ex.Message}");
        }
        finally
        {
            if (lease.Release(client)) log.Info($"lease released: {client} disconnected");
            await pipe.DisposeAsync();
        }
    }
}
