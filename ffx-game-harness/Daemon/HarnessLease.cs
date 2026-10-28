using System;
using System.Threading;

namespace FfxGameHarness;

public sealed record LeaseHolder(string Client, string Reason, DateTime SinceUtc, DateTime LastActivityUtc);

// Bot: The one agent allowed to drive the harness. A lease ends when its holder releases it, disconnects, or goes
// IdleTimeout with no driving call running. The user claiming the harness cancels the driving calls in progress.
internal sealed class HarnessLease
{
    private static readonly TimeSpan IdleTimeout = TimeSpan.FromMinutes(10);

    private readonly object _lock = new();
    private LeaseHolder?    _holder;

    private CancellationTokenSource _claim = new();
    private int                     _driving;

    public LeaseHolder? Current
    {
        get { lock (_lock) return Live(); }
    }

    public bool TryAcquire(string client, string reason, out LeaseHolder holder)
    {
        lock (_lock)
        {
            LeaseHolder? current = Live();
            if (current != null && current.Client != client)
            {
                holder = current;
                return false;
            }

            DateTime now = DateTime.UtcNow;
            _holder = holder = new LeaseHolder(client, reason, current?.SinceUtc ?? now, now);
            return true;
        }
    }

    // Bot: Starts a driving call, ended by End. The returned source cancels with the caller's token or when the user
    // claims the harness.
    public CancellationTokenSource Require(string client, CancellationToken ct)
    {
        lock (_lock)
        {
            LeaseHolder? current = Live();
            if (current == null) throw new HarnessException("acquire_harness first: driving FFX needs the harness lease");
            if (current.Client != client) throw new HarnessException($"the harness is leased to {current.Client} ({current.Reason}); wait_for_harness, or work without it");
            _holder = current with { LastActivityUtc = DateTime.UtcNow };
            _driving++;
            return CancellationTokenSource.CreateLinkedTokenSource(ct, _claim.Token);
        }
    }

    public void End(string client)
    {
        lock (_lock)
        {
            _driving--;
            if (_holder?.Client == client) _holder = _holder with { LastActivityUtc = DateTime.UtcNow };
        }
    }

    public void PreemptCalls()
    {
        CancellationTokenSource claimed;
        lock (_lock) (claimed, _claim) = (_claim, new CancellationTokenSource());
        claimed.Cancel();
    }

    public bool Release(string client)
    {
        lock (_lock)
        {
            if (_holder?.Client != client) return false;
            _holder = null;
            return true;
        }
    }

    private LeaseHolder? Live()
    {
        if (_holder != null && _driving == 0 && DateTime.UtcNow - _holder.LastActivityUtc > IdleTimeout) _holder = null;
        return _holder;
    }
}
