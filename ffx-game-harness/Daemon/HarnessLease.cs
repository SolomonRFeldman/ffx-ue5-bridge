using System;
using System.Threading;

namespace FfxGameHarness;

// Bot: IdleSinceUtc is null while one of the holder's calls runs.
internal sealed record LeaseHolder(string Client, string Reason, Checkout Checkout, DateTime SinceUtc, DateTime? IdleSinceUtc)
{
    public int? IdleSeconds => IdleSinceUtc is { } since ? (int)(DateTime.UtcNow - since).TotalSeconds : null;
}

// Bot: The one agent allowed to drive the harness, and the checkout whose builds it runs. A lease ends when its holder
// releases it or disconnects, or when another client acquires it after IdleTimeout with no call from its holder; the
// holder's own calls never end it. Ending one, starting one and switching its checkout all run tearDown (the harness's
// FFX and editor stop) under the lock, until the daemon closes it to stop. The user claiming the harness cancels the
// driving calls in progress, and tearDown skips during a claim, so the next lease's start cleans up what the claim kept.
internal sealed class HarnessLease(Action tearDown)
{
    private static readonly TimeSpan IdleTimeout = TimeSpan.FromMinutes(10);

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
            if (_holder != null && _holder.Client != client && !IdledOut)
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

    // Bot: Time under a claim isn't the holder's idling, so a waiting acquire can't take over the moment the user returns.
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

    // Bot: The leases the stopping daemon's connections end leave the runner running; the next daemon's first acquire stops it.
    public void Close()
    {
        lock (_lock) _closed = true;
    }

    public bool Release(string client)
    {
        lock (_lock)
        {
            if (_holder?.Client != client) return false;
            EndLease();
            return true;
        }
    }

    private void MarkIdle(string client, DateTime? since)
    {
        lock (_lock)
        {
            if (_holder?.Client == client) _holder = _holder with { IdleSinceUtc = since };
        }
    }

    private bool IdledOut => _holder?.IdleSinceUtc is { } since && DateTime.UtcNow - since > IdleTimeout;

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
