using System;
using System.Diagnostics;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Answers one client's request: a catalog method under its access rules, or one of the protocol's (hello, cancel,
// catalog) or the user's commands (status, claim, return, shutdown). Drive methods run one at a time, and the lease
// holder's answers carry a notice while other agents wait for the harness.
internal sealed class HarnessRequestHandler(MethodRegistry methods, HarnessOwnership ownership, HarnessLease lease, HarnessQueue queue, HarnessStatus status,
                                            ViewerFeed feed, FfxCommands ffx, DaemonRestart restart, CallJournal journal, HarnessPaths paths, DaemonLog log)
{
    private readonly object _drivingLock = new();
    private string?         _driving;

    public event Action? ShutdownRequested;

    public async Task<HarnessReply> HandleAsync(string client, HarnessRequest request, CancellationToken ct)
    {
        HarnessReply reply = await JournaledAsync(client, request, ct);
        bool holds = lease.Current?.Client == client;
        return holds && methods.Find(request.Method) != null && !reply.Restarting ? reply with { Notice = queue.NoticeFor(client) } : reply;
    }

    private async Task<HarnessReply> JournaledAsync(string client, HarnessRequest request, CancellationToken ct)
    {
        if (!journal.Records(request.Method)) return await AnswerAsync(client, request, ct);

        string? checkout = lease.Current is { } holder && holder.Client == client ? holder.Checkout.Root : null;
        string id = journal.Start(client, checkout, request);
        var clock = Stopwatch.StartNew();
        HarnessReply reply = await AnswerAsync(client, request, ct);
        journal.End(id, client, request.Method, reply, clock.Elapsed);
        return reply;
    }

    private async Task<HarnessReply> AnswerAsync(string client, HarnessRequest request, CancellationToken ct)
    {
        HarnessMethod? method = methods.Find(request.Method);
        if (method != null && !restart.TryEnter()) return HarnessReply.Restart();

        lease.BeginCall(client);
        try
        {
            object? result = method != null ? await RunAsync(method, client, request, ct) : await ControlAsync(request, ct);
            return HarnessReply.Success(result);
        }
        catch (HarnessException ex)
        {
            return HarnessReply.Failure(ex.Message);
        }
        catch (OperationCanceledException) when (method is { Interruptible: true } && restart.InterruptToken.IsCancellationRequested && !ct.IsCancellationRequested)
        {
            return HarnessReply.Restart();
        }
        catch (OperationCanceledException) when (ct.IsCancellationRequested)
        {
            return HarnessReply.Failure($"{request.Method} was cancelled");
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            log.Error($"{request.Method} from {client} threw: {ex}");
            return HarnessReply.Failure($"internal error in {request.Method}: {ex.Message} (see {paths.DaemonLog})");
        }
        finally
        {
            lease.EndCall(client);
            if (method != null) restart.Exit();
        }
    }

    private async Task<object?> RunAsync(HarnessMethod method, string client, HarnessRequest request, CancellationToken ct)
    {
        method.CheckGiven(request.Params);
        if (method.Access == MethodAccess.Open)
        {
            using CancellationTokenSource? interruptible = method.Interruptible ? CancellationTokenSource.CreateLinkedTokenSource(ct, restart.InterruptToken) : null;
            return await method.Run(new MethodCall(method, client, request.Params, null, interruptible?.Token ?? ct));
        }

        using CancellationTokenSource drive = RequireHarness(client, ct, out LeaseHolder holder);
        var call = new MethodCall(method, client, request.Params, holder, drive.Token);
        BeginDriving(method.Name);
        try
        {
            return await method.Run(call);
        }
        // Bot: A failed or cancelled call would leave its command, steer or pad script to run on in FFX.
        catch (Exception ex)
        {
            await ffx.AbandonInputAsync();
            if (ex is OperationCanceledException && !ct.IsCancellationRequested) throw new HarnessException($"the user claimed the harness during {method.Name}, which stopped it");
            throw;
        }
        finally
        {
            lock (_drivingLock) _driving = null;
        }
    }

    private void BeginDriving(string method)
    {
        lock (_drivingLock)
        {
            if (_driving != null)
                throw new HarnessException($"{_driving} is still running; harness calls that drive FFX go one at a time, so wait for its result before calling {method}");
            _driving = method;
        }
    }

    private async Task<object?> ControlAsync(HarnessRequest request, CancellationToken ct)
    {
        switch (request.Method)
        {
            case "hello":    return new HelloReply(Environment.ProcessId, methods.Catalog.Version);
            // Bot: Arriving is what cancels the call before it; see HarnessConnection.
            case "cancel":   return null;
            case "catalog":  return methods.Catalog;
            // Bot: The user's command and the viewer's poll; agents call harness_status.
            case "status":   return await status.ReportAsync(ct);
            // Bot: The viewer's poll of the game.
            case "watch":    return feed.Report(HarnessParams.OptStr(request.Params, "mesh_key"));
            case "claim":    ownership.Claim("the user claimed the harness"); lease.PreemptCalls(); log.Info("user claimed the harness"); return await status.ReportAsync(ct);
            case "return":   ownership.Return(); lease.RestartIdle(); log.Info("user returned the harness"); return await status.ReportAsync(ct);
            case "shutdown": return Shutdown(HarnessParams.Bool(request.Params, "force", false));
        }
        throw new HarnessException($"unknown method '{request.Method}'");
    }

    private object Shutdown(bool force)
    {
        if (!force && lease.Current is { } holder)
            throw new HarnessException($"the harness is leased to {holder.Client} ({holder.Reason}); stop-daemon --force stops the daemon anyway");
        if (!force && ownership.Claimed)
            throw new HarnessException($"the harness is claimed ({ownership.Evaluate().Reason}); return it first, or stop-daemon --force");

        log.Info($"stopping the daemon{(force ? " (forced)" : "")}; the runner keeps running");
        ShutdownRequested?.Invoke();
        return new { ShuttingDown = true };
    }

    private CancellationTokenSource RequireHarness(string client, CancellationToken ct, out LeaseHolder holder)
    {
        UserHold user = ownership.Evaluate();
        if (user.Holds) throw new HarnessException($"the user has the harness ({user.Reason}); work without it, or wait_for_harness");
        return lease.Require(client, ct, out holder);
    }
}
