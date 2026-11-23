using System;
using System.Diagnostics;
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
                                            CaptureService capture, RecordingService recorder, CallJournal journal, HarnessPaths paths, DaemonLog log)
{
    public event Action? ShutdownRequested;

    public async Task<HarnessReply> HandleAsync(string client, HarnessRequest request, CancellationToken ct)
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
        lease.BeginCall(client);
        try
        {
            return HarnessReply.Success(await DispatchAsync(client, request.Method, request.Params, ct));
        }
        catch (HarnessException ex)
        {
            return HarnessReply.Failure(ex.Message);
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
        }
    }

    private async Task<object?> DispatchAsync(string client, string method, JsonObject? p, CancellationToken ct)
    {
        switch (method)
        {
            case "hello":            return new { DaemonPid = Environment.ProcessId };
            // Bot: Arriving is what cancels the call before it; see HarnessConnection.
            case "cancel":           return null;
            case "status":           return await StatusAsync(ct);
            case "acquire":          return Acquire(client, Str(p, "reason"), Checkout.At(Str(p, "checkout")));
            case "release":          return new { Released = lease.Release(client) };
            case "claim":            ownership.Claim("the user claimed the harness"); lease.PreemptCalls(); log.Info("user claimed the harness"); return await StatusAsync(ct);
            case "return":           ownership.Return(); lease.RestartIdle(); log.Info("user returned the harness"); return await StatusAsync(ct);
            case "resume":           ownership.TakeBack(client); lease.RestartIdle(); log.Info($"{client} took the harness back"); return await StatusAsync(ct);
            case "shutdown":         return Shutdown(Bool(p, "force", false));

            case "snapshot":         return await ffx.CurrentAsync(ct);
            case "wait_ticks":       return await ffx.WaitTicksAsync(UInt(p, "ticks"), ct);
            case "wait_for_level":   return await ffx.WaitForLevelAsync(Str(p, "level"), UInt(p, "within_ticks", 1800), ct);
            case "observe":          return await ObserveAsync(client, p, ct);
            case "capture":          return await capture.CaptureAsync(OptStr(p, "label"), ct);
            case "walkmesh":         return await room.DescribeAsync(ct);
        }

        using CancellationTokenSource drive = RequireHarness(client, ct, out LeaseHolder holder);
        try
        {
            return await DriveAsync(method, p, holder, drive.Token);
        }
        // Bot: A failed or cancelled call would leave its command, steer or pad script to run on in FFX.
        catch (Exception ex)
        {
            await ffx.AbandonInputAsync();
            if (ex is OperationCanceledException && !ct.IsCancellationRequested) throw new HarnessException($"the user claimed the harness during {method}, which stopped it");
            throw;
        }
    }

    private async Task<object?> DriveAsync(string method, JsonObject? p, LeaseHolder holder, CancellationToken ct)
    {
        Checkout checkout = holder.Checkout;
        switch (method)
        {
            case "start_ffx":     return await launcher.StartAsync(checkout, Bool(p, "debugger", false), Bool(p, "native_display", false), ct);
            case "stop_ffx":      return new { Stopped = launcher.Stop() };
            case "start_ue5":     return await ue5.StartAsync(checkout, StrArray(p, "mods"), ct);
            case "stop_ue5":      return new { Stopped = ue5.Stop() };
            case "hold":          return await ffx.HoldMeasuredAsync(StrArray(p, "buttons"), Sticks(p), UInt(p, "ticks"), ct);
            case "press":         return await ffx.PressAsync(Str(p, "button"), UInt(p, "ticks", 3), ct);
            case "pick_menu":     return await new MenuPicker(ffx).PickAsync(Str(p, "label"), ct);
            case "release_input": return await ffx.ReleaseInputAsync(ct);
            case "warp":          return await ffx.WarpAsync(Int(p, "room"), Int(p, "entrance"), Bool(p, "fade", true), ct);
            case "walk_to":       return await walker.WalkToAsync(Float(p, "x"), Float(p, "z"), UInt(p, "max_ticks", 900),
                                                                  Bool(p, "stop_on_room_change", true), ct);
            case "take_exit":     return await walker.TakeExitAsync(Int(p, "exit"), UInt(p, "max_ticks", 900), ct);
            case "encounters":    return await ffx.SetEncountersAsync(Str(p, "rate"), ct);
            case "run_scenario":  return await scenarios.RunAsync(Scenario.Load(ScenarioPath(Str(p, "scenario"), checkout)), ct);
            case "hand_to_user":  return await HandToUserAsync(holder.Client, Str(p, "question"), ct);
            case "start_recording": return await recorder.StartAsync(holder.Client, OptStr(p, "label"), Int(p, "seconds", RecordingService.MaxSeconds), RecordedWindows(p), ct);
            case "stop_recording":  return await recorder.StopAsync(holder.Client, ct);
            case "trim_recording":  return await recorder.TrimAsync(new ClipRange(Double(p, "from"), Double(p, "to")), ct);
        }

        throw new HarnessException($"unknown method '{method}'");
    }

    private static string[] RecordedWindows(JsonObject? p) => p?["windows"] is null ? [CaptureWindows.Ue5] : StrArray(p, "windows");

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

    private async Task<object> HandToUserAsync(string client, string question, CancellationToken ct)
    {
        ownership.Claim($"{client} handed the harness over, asking: {question}", client);
        log.Info($"{client} handed the harness to the user: {question}");
        return await StatusAsync(ct);
    }

    private async Task<ScenarioReport> ObserveAsync(string client, JsonObject? p, CancellationToken ct)
    {
        Scenario observe = Scenario.Observe(UInt(p, "ticks"), StrArray(p, "checks"));
        if (ownership.Evaluate().Holds) return await scenarios.RunAsync(observe, ct);

        using CancellationTokenSource drive = lease.Require(client, ct, out _);
        return await scenarios.RunAsync(observe, ct);
    }

    private object Acquire(string client, string reason, Checkout checkout)
    {
        UserHold user = ownership.Evaluate();
        if (user.Holds) return new { Granted = false, Holder = "user", Reason = user.Reason, Checkout = (string?)null };

        bool granted = lease.TryAcquire(client, reason, checkout, out LeaseHolder holder);
        if (granted) log.Info($"lease to {client} for {checkout.Root}: {reason}");
        return new { Granted = granted, Holder = holder.Client, Reason = holder.Reason, Checkout = (string?)holder.Checkout.Root };
    }

    private CancellationTokenSource RequireHarness(string client, CancellationToken ct, out LeaseHolder holder)
    {
        UserHold user = ownership.Evaluate();
        if (user.Holds) throw new HarnessException($"the user has the harness ({user.Reason}); work without it, or wait_for_harness");
        return lease.Require(client, ct, out holder);
    }

    private static string ScenarioPath(string scenario, Checkout checkout)
    {
        string path = Path.IsPathRooted(scenario) ? scenario : Path.Combine(checkout.ScenarioDir, scenario);
        return Path.HasExtension(path) ? path : path + ".json";
    }
}
