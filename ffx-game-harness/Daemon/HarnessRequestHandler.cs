using System;
using System.IO;
using System.Text.Json.Nodes;
using System.Threading;
using System.Threading.Tasks;

using static FfxGameHarness.HarnessParams;

namespace FfxGameHarness;

// Bot: Answers one client's request. Observing (status, snapshot, waits) is open to everyone; driving needs the lease,
// and is refused while the user holds the harness. observe records, so it needs the lease unless the user holds it.
internal sealed class HarnessRequestHandler(HarnessOwnership ownership, HarnessLease lease, FfxLauncher launcher, Ue5Launcher ue5,
                                            FfxCommands ffx, Walker walker, RoomLayout room, ScenarioRunner scenarios,
                                            CaptureService capture, HarnessPaths paths, DaemonLog log)
{
    public event Action? ShutdownRequested;

    public async Task<HarnessReply> HandleAsync(string client, HarnessRequest request, CancellationToken ct)
    {
        try
        {
            return HarnessReply.Success(await DispatchAsync(client, request.Method, request.Params, ct));
        }
        catch (HarnessException ex)
        {
            return HarnessReply.Failure(ex.Message);
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            log.Error($"{request.Method} from {client} threw: {ex}");
            return HarnessReply.Failure($"internal error in {request.Method}: {ex.Message} (see {paths.DaemonLog})");
        }
    }

    private async Task<object?> DispatchAsync(string client, string method, JsonObject? p, CancellationToken ct)
    {
        switch (method)
        {
            case "hello":            return new { DaemonPid = Environment.ProcessId };
            case "status":           return await StatusAsync(ct);
            case "acquire":          return Acquire(client, Str(p, "reason"));
            case "release":          return new { Released = lease.Release(client) };
            case "claim":            ownership.Claim(); lease.PreemptCalls(); log.Info("user claimed the harness"); return await StatusAsync(ct);
            case "return":           ownership.Return(); log.Info("user returned the harness"); return await StatusAsync(ct);
            case "shutdown":         ShutdownRequested?.Invoke(); return new { ShuttingDown = true };

            case "snapshot":         return await ffx.CurrentAsync(ct);
            case "wait_ticks":       return await ffx.WaitTicksAsync(UInt(p, "ticks"), ct);
            case "wait_for_level":   return await ffx.WaitForLevelAsync(Str(p, "level"), UInt(p, "within_ticks", 1800), ct);
            case "observe":          return await ObserveAsync(client, p, ct);
            case "capture":          return await capture.CaptureAsync(OptStr(p, "label"), ct);
            case "walkmesh":         return await room.DescribeAsync(ct);
        }

        using CancellationTokenSource drive = RequireHarness(client, ct);
        try
        {
            return await DriveAsync(method, p, drive.Token);
        }
        // Bot: A failed or cancelled call would leave its command, steer or pad script to run on in FFX.
        catch (Exception ex)
        {
            await ffx.AbandonInputAsync();
            if (ex is OperationCanceledException && !ct.IsCancellationRequested) throw new HarnessException($"the user claimed the harness during {method}, which stopped it");
            throw;
        }
        finally
        {
            lease.End(client);
        }
    }

    private async Task<object?> DriveAsync(string method, JsonObject? p, CancellationToken ct)
    {
        switch (method)
        {
            case "start_ffx":     return await launcher.StartAsync(Bool(p, "debugger", false), ct);
            case "stop_ffx":      return new { Stopped = launcher.Stop() };
            case "start_ue5":     return await ue5.StartAsync(ct);
            case "stop_ue5":      return new { Stopped = ue5.Stop() };
            case "hold":          return await ffx.HoldMeasuredAsync(StrArray(p, "buttons"), Sticks(p), UInt(p, "ticks"), ct);
            case "press":         return await ffx.PressAsync(Str(p, "button"), UInt(p, "ticks", 3), ct);
            case "release_input": return await ffx.ReleaseInputAsync(ct);
            case "warp":          return await ffx.WarpAsync(Int(p, "room"), Int(p, "entrance"), Bool(p, "fade", true), ct);
            case "walk_to":       return await walker.WalkToAsync(Float(p, "x"), Float(p, "z"), UInt(p, "max_ticks", 900),
                                                                  Bool(p, "stop_on_room_change", true), ct);
            case "take_exit":     return await walker.TakeExitAsync(Int(p, "exit"), UInt(p, "max_ticks", 900), ct);
            case "encounters":    return await ffx.SetEncountersAsync(Str(p, "rate"), ct);
            case "run_scenario":  return await scenarios.RunAsync(Scenario.Load(ScenarioPath(Str(p, "scenario"))), ct);
        }

        throw new HarnessException($"unknown method '{method}'");
    }

    private async Task<object> StatusAsync(CancellationToken ct)
    {
        UserHold user = ownership.Evaluate();
        bool ticking = await ffx.IsTickingAsync(ct);
        return new
        {
            DaemonPid = Environment.ProcessId,
            UserHoldsHarness = user.Holds,
            UserReason = user.Reason,
            Lease = lease.Current,
            Processes = ownership.Survey(),
            FfxTicking = ticking,
            Ffx = ticking ? ffx.LastSnapshot() : null,
        };
    }

    private async Task<ScenarioReport> ObserveAsync(string client, JsonObject? p, CancellationToken ct)
    {
        Scenario observe = Scenario.Observe(UInt(p, "ticks"), StrArray(p, "checks"));
        if (ownership.Evaluate().Holds) return await scenarios.RunAsync(observe, ct);

        using CancellationTokenSource drive = lease.Require(client, ct);
        try
        {
            return await scenarios.RunAsync(observe, ct);
        }
        finally
        {
            lease.End(client);
        }
    }

    private object Acquire(string client, string reason)
    {
        UserHold user = ownership.Evaluate();
        if (user.Holds) return new { Granted = false, Holder = "user", Reason = user.Reason };

        bool granted = lease.TryAcquire(client, reason, out LeaseHolder holder);
        if (granted) log.Info($"lease to {client}: {reason}");
        return new { Granted = granted, Holder = holder.Client, Reason = holder.Reason };
    }

    private CancellationTokenSource RequireHarness(string client, CancellationToken ct)
    {
        UserHold user = ownership.Evaluate();
        if (user.Holds) throw new HarnessException($"the user has the harness ({user.Reason}); work without it, or wait_for_harness");
        return lease.Require(client, ct);
    }

    private string ScenarioPath(string scenario)
    {
        string path = Path.IsPathRooted(scenario) ? scenario : Path.Combine(paths.ScenarioDir, scenario);
        return Path.HasExtension(path) ? path : path + ".json";
    }
}
