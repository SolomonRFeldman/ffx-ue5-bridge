using System;
using System.Diagnostics;
using System.IO;
using System.IO.Pipes;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: A connection to the harness daemon, starting the daemon when none is running. One connection is one client
// for lease purposes, so an MCP server holds a single connection for its life.
public sealed class HarnessClient(string identity) : IAsyncDisposable
{
    private static readonly TimeSpan DaemonStartTimeout = TimeSpan.FromSeconds(10);

    private readonly SemaphoreSlim _gate = new(1, 1);

    private NamedPipeClientStream? _pipe;
    private StreamReader?          _reader;
    private StreamWriter?          _writer;

    public async Task<JsonNode?> CallAsync(string method, object? parameters, CancellationToken ct)
    {
        await _gate.WaitAsync(ct);
        try
        {
            await EnsureConnectedAsync(ct);
            await WriteAsync(method, parameters);
            Task<string?> reply = _reader!.ReadLineAsync();
            try
            {
                return Parse(await reply.WaitAsync(ct), method);
            }
            // Bot: The daemon cancels a call when the next line arrives. Reading both replies keeps the connection, and
            // with it the lease, alive.
            catch (OperationCanceledException) when (ct.IsCancellationRequested)
            {
                await WriteAsync("cancel", null);
                await reply;
                await _reader.ReadLineAsync();
                throw;
            }
        }
        catch (IOException ex)
        {
            await DropAsync();
            throw new HarnessException($"lost the harness daemon ({ex.Message}); any lease is gone, call again to reconnect");
        }
        finally
        {
            _gate.Release();
        }
    }

    private Task WriteAsync(string method, object? parameters)
    {
        var request = new HarnessRequest(method, parameters == null ? null : JsonSerializer.SerializeToNode(parameters, HarnessProtocol.Json)!.AsObject());
        return _writer!.WriteLineAsync(JsonSerializer.Serialize(request, HarnessProtocol.Json));
    }

    private static JsonNode? Parse(string? line, string method)
    {
        if (line == null) throw new IOException("the daemon closed the pipe");
        HarnessReply reply = JsonSerializer.Deserialize<HarnessReply>(line, HarnessProtocol.Json) ?? throw new IOException("empty reply");
        return reply.Ok ? reply.Result : throw new HarnessException(reply.Error ?? $"{method} failed");
    }

    private async Task EnsureConnectedAsync(CancellationToken ct)
    {
        if (_pipe is { IsConnected: true }) return;
        await DropAsync();

        var pipe = new NamedPipeClientStream(".", HarnessProtocol.PipeName, PipeDirection.InOut, PipeOptions.Asynchronous);
        if (!await TryConnectAsync(pipe, TimeSpan.FromMilliseconds(300), ct))
        {
            StartDaemon();
            if (!await TryConnectAsync(pipe, DaemonStartTimeout, ct))
                throw new HarnessException($"the harness daemon didn't start within {DaemonStartTimeout.TotalSeconds:0}s; see ffx-game-harness/run/daemon.log");
        }

        _pipe   = pipe;
        _reader = new StreamReader(pipe);
        _writer = new StreamWriter(pipe) { AutoFlush = true };
        await WriteAsync("hello", new { Client = identity });
        Parse(await _reader.ReadLineAsync(), "hello");
    }

    private static async Task<bool> TryConnectAsync(NamedPipeClientStream pipe, TimeSpan timeout, CancellationToken ct)
    {
        try
        {
            await pipe.ConnectAsync(timeout, ct);
            return true;
        }
        catch (TimeoutException)
        {
            return false;
        }
    }

    // Bot: Shell-executed so the daemon inherits none of this process's handles, stdio included.
    private static void StartDaemon()
        => Process.Start(new ProcessStartInfo(Environment.ProcessPath!, "daemon")
        {
            UseShellExecute = true,
            WindowStyle     = ProcessWindowStyle.Hidden,
        });

    private async Task DropAsync()
    {
        if (_pipe != null) await _pipe.DisposeAsync();
        _pipe   = null;
        _reader = null;
        _writer = null;
    }

    public async ValueTask DisposeAsync() => await DropAsync();
}
