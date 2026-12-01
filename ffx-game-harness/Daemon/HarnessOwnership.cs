using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Text.Json.Serialization;

namespace FfxGameHarness;

// Bot: The checkout and content hash of the build a harness process runs; Debugger and NativeDisplay are FFX's only,
// Mods (the UE5 mods it enables) and Standalone (null when not) the editor's only.
public sealed record RunnerBuild(string Checkout, string Hash,
                                 [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] bool? Debugger,
                                 [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] bool? NativeDisplay,
                                 [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] string? Mods = null,
                                 [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] bool? Standalone = null);

public sealed record HarnessProcess(string Name, int Pid, string Owner, RunnerBuild? Build);

public sealed record UserHold(bool Holds, string? Reason);

// Bot: Who the harness's processes belong to. A game, or an editor on the harness's project, that the harness didn't start
// is the user's, and while the user has anything running, or has claimed the harness, agents keep their hands off.
internal sealed class HarnessOwnership
{
    private static readonly string[] ProcessNames = ["FFX", "fhstage0", HarnessProcesses.Editor];

    private readonly HarnessStateStore _store;
    private readonly HarnessProcesses  _processes;
    private readonly HarnessState      _state;
    private readonly object            _lock = new();

    public HarnessOwnership(HarnessStateStore store, HarnessProcesses processes)
    {
        _store     = store;
        _processes = processes;
        _state     = store.Load();
    }

    public void Adopt(Process process, RunnerBuild build)
    {
        lock (_lock)
        {
            TrackedProcess tracked = Track(process);
            _state.Owned.Add(new OwnedProcess(tracked.Name, tracked.Pid, tracked.StartTicks, build));
            _store.Save(_state);
        }
    }

    public IReadOnlyList<HarnessProcess> Survey()
    {
        lock (_lock)
        {
            var running = Running().ToList();
            Prune(running);
            return running.Select(Describe).ToList();
        }
    }

    public IReadOnlyList<int> OwnedPids(string name)
        => Survey().Where(p => p.Name == name && p.Owner == "harness").Select(p => p.Pid).ToList();

    public HarnessProcess? Owned(string name) => Survey().FirstOrDefault(p => p.Name == name && p.Owner == "harness");

    public UserHold Evaluate()
    {
        IReadOnlyList<HarnessProcess> processes = Survey();
        lock (_lock)
        {
            if (_state.UserClaim) return new UserHold(true, _state.ClaimReason);

            HarnessProcess? theirs = processes.FirstOrDefault(p => p.Owner == "user");
            return theirs == null
                ? new UserHold(false, null)
                : new UserHold(true, $"the user's {theirs.Name} (pid {theirs.Pid}) is running");
        }
    }

    public bool Claimed
    {
        get { lock (_lock) return _state.UserClaim; }
    }

    // Bot: handedOverBy names the agent whose hand_to_user made the claim; only that agent can take it back.
    public void Claim(string reason, string? handedOverBy = null)
    {
        lock (_lock)
        {
            _state.UserClaim    = true;
            _state.ClaimReason  = reason;
            _state.HandedOverBy = handedOverBy;
            _store.Save(_state);
        }
    }

    public void Return()
    {
        lock (_lock) ClearClaim();
    }

    public void TakeBack(string client)
    {
        lock (_lock)
        {
            if (!_state.UserClaim) throw new HarnessException("there's no hand-off to take back (a hand_to_user ends when the user returns it, or with its lease after 30 minutes with no harness calls; harness_status shows whether you still hold the lease)");
            if (_state.HandedOverBy != client)
                throw new HarnessException($"the user holds the harness ({_state.ClaimReason}); only they can return it");
            ClearClaim();
        }
    }

    // Bot: Ends a hand-off client made. False while a claim the user made themselves holds.
    public bool EndHandOverBy(string client)
    {
        lock (_lock)
        {
            if (!_state.UserClaim) return true;
            if (_state.HandedOverBy != client) return false;
            ClearClaim();
            return true;
        }
    }

    public void Forget(int pid)
    {
        lock (_lock)
        {
            _state.Owned.RemoveAll(p => p.Pid == pid);
            _store.Save(_state);
        }
    }

    private void ClearClaim()
    {
        _state.UserClaim    = false;
        _state.ClaimReason  = null;
        _state.HandedOverBy = null;
        _store.Save(_state);
    }

    private HarnessProcess Describe(TrackedProcess process)
    {
        OwnedProcess? owned = _state.Owned.FirstOrDefault(o => o.Is(process));
        return new HarnessProcess(process.Name, process.Pid, owned == null ? "user" : "harness", owned?.Build);
    }

    private void Prune(List<TrackedProcess> running)
    {
        if (_state.Owned.RemoveAll(o => !running.Any(o.Is)) > 0) _store.Save(_state);
    }

    private IEnumerable<TrackedProcess> Running()
        => ProcessNames.SelectMany(_processes.ByName).Select(TrackRunning).OfType<TrackedProcess>();

    // Bot: Null for a process that exited between being listed and being read.
    private static TrackedProcess? TrackRunning(Process process)
    {
        try { return Track(process); }
        catch (InvalidOperationException) when (process.HasExited) { return null; }
    }

    private static TrackedProcess Track(Process process)
        => new(process.ProcessName, process.Id, process.StartTime.ToUniversalTime().Ticks);
}
