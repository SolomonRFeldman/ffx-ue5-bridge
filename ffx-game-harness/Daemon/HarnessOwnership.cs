using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;

namespace FfxGameHarness;

public sealed record HarnessProcess(string Name, int Pid, string Owner);

public sealed record UserHold(bool Holds, string? Reason);

// Bot: Who the harness's processes belong to. A game or editor the harness didn't start is the user's, and while the user
// has anything running, or has claimed the harness, agents keep their hands off. "return" lends the user's running
// processes to agents: they may drive them, never stop them.
internal sealed class HarnessOwnership
{
    private static readonly string[] ProcessNames = ["FFX", "fhstage0", "UnrealEditor"];

    private readonly HarnessStateStore _store;
    private readonly HarnessState      _state;
    private readonly object            _lock = new();

    public HarnessOwnership(HarnessStateStore store)
    {
        _store = store;
        _state = store.Load();
    }

    public void Adopt(Process process)
    {
        lock (_lock)
        {
            _state.Owned.Add(Track(process));
            _store.Save(_state);
        }
    }

    // Bot: Whether the FFX the harness last launched has Fahrenheit's debugger attached.
    public bool FfxDebugger
    {
        get { lock (_lock) return _state.FfxDebugger; }
        set
        {
            lock (_lock)
            {
                _state.FfxDebugger = value;
                _store.Save(_state);
            }
        }
    }

    public IReadOnlyList<HarnessProcess> Survey()
    {
        lock (_lock)
        {
            var running = Running().ToList();
            Prune(running);
            return running.Select(p => new HarnessProcess(p.Name, p.Pid, OwnerOf(p))).ToList();
        }
    }

    public IReadOnlyList<int> OwnedPids(string name) => Pids(name, "harness");

    public IReadOnlyList<int> LentPids(string name) => Pids(name, "lent");

    private IReadOnlyList<int> Pids(string name, string owner)
        => Survey().Where(p => p.Name == name && p.Owner == owner).Select(p => p.Pid).ToList();

    public UserHold Evaluate()
    {
        IReadOnlyList<HarnessProcess> processes = Survey();
        lock (_lock)
        {
            if (_state.UserClaim) return new UserHold(true, "the user claimed the harness");

            HarnessProcess? theirs = processes.FirstOrDefault(p => p.Owner == "user");
            return theirs == null
                ? new UserHold(false, null)
                : new UserHold(true, $"the user's {theirs.Name} (pid {theirs.Pid}) is running");
        }
    }

    public void Claim()
    {
        lock (_lock)
        {
            _state.UserClaim = true;
            _store.Save(_state);
        }
    }

    public void Return()
    {
        lock (_lock)
        {
            _state.UserClaim = false;
            foreach (TrackedProcess process in Running().Where(p => OwnerOf(p) == "user"))
                _state.Lent.Add(process);
            _store.Save(_state);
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

    private string OwnerOf(TrackedProcess process)
        => _state.Owned.Contains(process) ? "harness" : _state.Lent.Contains(process) ? "lent" : "user";

    private void Prune(List<TrackedProcess> running)
    {
        int before = _state.Owned.Count + _state.Lent.Count;
        _state.Owned.RemoveAll(p => !running.Contains(p));
        _state.Lent.RemoveAll(p => !running.Contains(p));
        if (_state.Owned.Count + _state.Lent.Count != before) _store.Save(_state);
    }

    private static IEnumerable<TrackedProcess> Running()
        => ProcessNames.SelectMany(Process.GetProcessesByName).Select(TrackRunning).OfType<TrackedProcess>();

    // Bot: Null for a process that exited between being listed and being read.
    private static TrackedProcess? TrackRunning(Process process)
    {
        try { return Track(process); }
        catch (InvalidOperationException) when (process.HasExited) { return null; }
    }

    private static TrackedProcess Track(Process process)
        => new(process.ProcessName, process.Id, process.StartTime.ToUniversalTime().Ticks);
}
