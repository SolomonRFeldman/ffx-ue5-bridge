using System;
using System.Diagnostics;
using System.IO;
using System.IO.Pipes;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Calls the harness daemon as one named client, a pipe per call, starting the daemon when none answers. A call the
// daemon turns away while it restarts onto a new build goes again to its successor. Closing a call's pipe cancels it.
internal sealed class HarnessClient(string identity)
{
    private static readonly TimeSpan DaemonStartTimeout = TimeSpan.FromSeconds(10);
    private static readonly TimeSpan RestartRetry       = TimeSpan.FromMilliseconds(250);

    public async Task<JsonNode?> CallAsync(string method, JsonObject? parameters, CancellationToken ct)
    {
        HarnessReply reply = await SendAsync(method, parameters, ct);
        return reply.Ok ? reply.Result : throw new HarnessException(reply.Error ?? $"{method} failed");
    }

    public async Task<HarnessReply> SendAsync(string method, JsonObject? parameters, CancellationToken ct)
    {
        while (true)
        {
            await using HarnessPipe pipe = await ConnectAsync(ct);
            HarnessReply reply;
            try
            {
                reply = await pipe.SendAsync(method, parameters, ct);
            }
            catch (IOException ex)
            {
                throw new HarnessException($"lost the harness daemon during {method} ({ex.Message}); see ffx-game-harness/run/daemon.log");
            }

            if (!reply.Restarting) return reply;
            await Task.Delay(RestartRetry, ct);
        }
    }

    public Task<JsonNode?> CallAsync(string method, object? parameters, CancellationToken ct)
        => CallAsync(method, parameters == null ? null : JsonSerializer.SerializeToNode(parameters, HarnessProtocol.Json)!.AsObject(), ct);

    public async Task<HarnessPipe> ConnectAsync(CancellationToken ct)
    {
        var stream = new NamedPipeClientStream(".", HarnessProtocol.PipeName, PipeDirection.InOut, PipeOptions.Asynchronous);
        try
        {
            if (!await TryConnectAsync(stream, TimeSpan.FromMilliseconds(300), ct))
            {
                StartDaemon();
                if (!await TryConnectAsync(stream, DaemonStartTimeout, ct))
                    throw new HarnessException($"the harness daemon didn't start within {DaemonStartTimeout.TotalSeconds:0}s; see ffx-game-harness/run/daemon.log");
            }
            return await HarnessPipe.OpenAsync(stream, identity, ct);
        }
        catch
        {
            await stream.DisposeAsync();
            throw;
        }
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

    // Bot: Shell-executed so the daemon inherits none of this process's handles, stdio included. The daemon is the exe
    // beside this one, which after a harness build is the new build even while this process runs the old. Locating its paths
    // first reports a game folder it can't find to the caller, where the hidden daemon would only exit.
    private static void StartDaemon()
    {
        HarnessPaths.Locate();
        Process.Start(new ProcessStartInfo(Path.Combine(AppContext.BaseDirectory, "ffx-game-harness.exe"), "daemon")
        {
            UseShellExecute = true,
            WindowStyle     = ProcessWindowStyle.Hidden,
        });
    }
}

// Bot: One open connection to the daemon, past its hello.
internal sealed class HarnessPipe : IAsyncDisposable
{
    private readonly NamedPipeClientStream _stream;
    private readonly StreamReader          _reader;
    private readonly StreamWriter          _writer;

    private HarnessPipe(NamedPipeClientStream stream, HelloReply hello)
    {
        _stream = stream;
        _reader = new StreamReader(stream);
        _writer = new StreamWriter(stream) { AutoFlush = true };
        Hello   = hello;
    }

    public HelloReply Hello { get; private set; }

    public static async Task<HarnessPipe> OpenAsync(NamedPipeClientStream stream, string identity, CancellationToken ct)
    {
        var pipe = new HarnessPipe(stream, new HelloReply(0, ""));
        HarnessReply reply = await pipe.SendAsync("hello", new JsonObject { ["client"] = identity }, ct);
        if (!reply.Ok) throw new HarnessException(reply.Error ?? "the daemon refused hello");
        pipe.Hello = reply.Result.Deserialize<HelloReply>(HarnessProtocol.Json) ?? throw new IOException("empty hello reply");
        return pipe;
    }

    public async Task<HarnessReply> SendAsync(string method, JsonObject? parameters, CancellationToken ct)
    {
        await _writer.WriteLineAsync(JsonSerializer.Serialize(new HarnessRequest(method, parameters), HarnessProtocol.Json));
        string line = await _reader.ReadLineAsync(ct) ?? throw new IOException("the daemon closed the pipe");
        return JsonSerializer.Deserialize<HarnessReply>(line, HarnessProtocol.Json) ?? throw new IOException("empty reply");
    }

    // Bot: Returns when the daemon closes the connection, as it does when it stops or restarts.
    public async Task WaitClosedAsync(CancellationToken ct)
    {
        while (await _reader.ReadLineAsync(ct) != null) { }
    }

    public async ValueTask DisposeAsync() => await _stream.DisposeAsync();
}
