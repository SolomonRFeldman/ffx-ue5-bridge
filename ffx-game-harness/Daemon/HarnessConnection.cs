using System;
using System.IO;
using System.IO.Pipes;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: One pipe of a client, named by its first request, hello. A line arriving while a call runs (a cancel request, or
// the pipe closing) cancels that call from its next await on; when the client's last pipe closes its lease ends.
internal sealed class HarnessConnection(NamedPipeServerStream pipe, int number, HarnessRequestHandler handler, HarnessLease lease,
                                        ClientConnections connections, DaemonLog log)
{
    public async Task RunAsync(CancellationToken ct)
    {
        string  client = $"client #{number}";
        string? named  = null;
        try
        {
            using var reader = new StreamReader(pipe);
            using var writer = new StreamWriter(pipe) { AutoFlush = true };

            Task<string?> nextLine = reader.ReadLineAsync(ct).AsTask();
            while (await nextLine is { } line)
            {
                HarnessRequest request = JsonSerializer.Deserialize<HarnessRequest>(line, HarnessProtocol.Json)
                                  ?? throw new IOException("empty request");
                if (request.Method == "hello" && named == null)
                {
                    client = named = HarnessParams.Str(request.Params, "client");
                    connections.Open(named);
                }

                // Bot: A client waits for each reply, so the next read only ends early on a cancel or a hang-up.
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
            try
            {
                if (named != null && connections.Close(named) && lease.Release(named)) log.Info($"lease released: {named} disconnected");
            }
            // Bot: Nobody is left to tell. The lease is already free; the next acquire's tearDown retries the stop.
            catch (Exception ex)
            {
                log.Error($"tearing down {client}'s lease failed: {ex.Message}");
            }
            await pipe.DisposeAsync();
        }
    }
}
