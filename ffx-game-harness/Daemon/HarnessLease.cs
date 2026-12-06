using System;
using System.Threading;

namespace FfxGameHarness;

// Bot: IdleSinceUtc is null while one of the holder's calls runs.
internal sealed record LeaseHolder(string Client, string Reason, Checkout Checkout, DateTime SinceUtc, DateTime? IdleSinceUtc)
{
    public int? IdleSeconds => IdleSinceUtc is { } since ? (int)(DateTime.UtcNow - since).TotalSeconds : null;
}

// Bot: The one agent allowed to drive the harness, and the checkout whose builds it runs. A lease ends when its holder
// releases it or disconnects, when another client (the first in HarnessQueue's line, which LeaseMethods checks)
// acquires it after TakeoverAfter with no call from its holder, or when
// IdleLeaseReaper ends it after longer still; the holder's own calls never end it. Ending one, starting one and
// switching its checkout all run tearDown (the harness's FFX and editor stop) under the lock, until the daemon closes it
// to stop. The user claiming the harness cancels the
// driving calls in progress, and tearDown skips during a claim, so the next lease's start cleans up what the claim kept.
internal sealed class HarnessLease(Action tearDown)
{
    private static readonly TimeSpan TakeoverAfter = TimeSpan.FromMinutes(10);

    private readonly object _lock = new();
    private LeaseHolder?    _holder;

    private CancellationTokenSource _claim = new();
    private bool                    _closed;

    public LeaseHolder? Current
    {
        get { lock (_lock) return _holder; }
    }

    public bool TryAcquire(string client, string reason, Checkout checkout, out LeaseHolder holder)
    {
        lock (_lock)
        {
            if (_holder != null && _holder.Client != client && !IdleFor(TakeoverAfter))
            {
                holder = _holder;
                return false;
            }

            if (_holder?.Client == client && string.Equals(_holder.Checkout.Root, checkout.Root, StringComparison.OrdinalIgnoreCase))
            {
                _holder = holder = _holder with { Reason = reason };
                return true;
            }

            EndLease();
            DateTime now = DateTime.UtcNow;
            _holder = holder = new LeaseHolder(client, reason, checkout, now, now);
            return true;
        }
    }

    // Bot: The lease a restarted daemon's predecessor handed over; see LeaseHandoff.
    public void Restore(LeaseHolder holder)
    {
        lock (_lock) _holder ??= holder;
    }

    // Bot: The returned source cancels with the caller's token or when the user claims the harness.
    public CancellationTokenSource Require(string client, CancellationToken ct, out LeaseHolder holder)
    {
        lock (_lock)
        {
            if (_holder == null) throw new HarnessException("acquire_harness first: driving FFX needs the harness lease");
            if (_holder.Client != client) throw new HarnessException($"the harness is leased to {_holder.Client} ({_holder.Reason}); wait_for_harness, or work without it");
            holder = _holder;
            return CancellationTokenSource.CreateLinkedTokenSource(ct, _claim.Token);
        }
    }

    public void BeginCall(string client) => MarkIdle(client, null);

    public void EndCall(string client) => MarkIdle(client, DateTime.UtcNow);

    // Bot: Time under a claim, or while someone plays the harness's game, isn't the holder's idling, so a waiting acquire
    // can't take over the moment the user returns or stops playing.
    public void RestartIdle()
    {
        lock (_lock)
        {
            if (_holder?.IdleSinceUtc != null) _holder = _holder with { IdleSinceUtc = DateTime.UtcNow };
        }
    }

    public void PreemptCalls()
    {
        CancellationTokenSource claimed;
        lock (_lock) (claimed, _claim) = (_claim, new CancellationTokenSource());
        claimed.Cancel();
    }

    // Bot: A stopping daemon's lease stays as it is: handed to its successor on a restart, or for a stop-daemon left with the
    // runner running, which the next daemon's first acquire stops.
    public void Close()
    {
        lock (_lock) _closed = true;
    }

    // Bot: A closed lease belongs to the stopping daemon's successor, or to nobody; its connections dropping changes nothing.
    public bool Release(string client)
    {
        lock (_lock)
        {
            if (_closed || _holder?.Client != client) return false;
            EndLease();
            return true;
        }
    }

    // Bot: Ends the lease when its holder has made no call for limit and mayEnd agrees, both under the lock so none of
    // the holder's calls can start in between. Returns the holder it ended.
    public LeaseHolder? EndIdle(TimeSpan limit, Predicate<LeaseHolder> mayEnd)
    {
        lock (_lock)
        {
            if (_holder is not { } holder || !IdleFor(limit) || !mayEnd(holder)) return null;
            EndLease();
            return holder;
        }
    }

    private void MarkIdle(string client, DateTime? since)
    {
        lock (_lock)
        {
            if (_holder?.Client == client) _holder = _holder with { IdleSinceUtc = since };
        }
    }

    private bool IdleFor(TimeSpan limit) => _holder?.IdleSinceUtc is { } since && DateTime.UtcNow - since > limit;

    // Bot: Runs under _lock, so nobody can take the lease until tearDown is done; a failed tearDown still ends it.
    private void EndLease()
    {
        try
        {
            if (!_closed) tearDown();
        }
        finally
        {
            _holder = null;
        }
    }
}
