using System;
using System.Collections.Generic;
using System.Linq;

namespace FfxGameHarness;

// Bot: LeftUtc is null while one of the waiter's wait_for_harness calls runs.
internal sealed record QueuedClient(string Client, string Reason, string Checkout, DateTime SinceUtc, DateTime? LeftUtc)
{
    public bool Waiting => LeftUtc == null;

    public int WaitedSeconds => (int)(DateTime.UtcNow - SinceUtc).TotalSeconds;
}

// Bot: The agents waiting for the lease, first come first served. A place lasts while its client's wait_for_harness
// runs, and for KeepPlaceFor after, so a wait that timed out keeps its place when sent again. Only the first client
// still waiting may take the lease; a held place isn't skipped for good, only passed over. The line lives in memory
// only: a daemon restart onto a new build starts it empty.
internal sealed class HarnessQueue
{
    private static readonly TimeSpan KeepPlaceFor = TimeSpan.FromMinutes(2);

    private readonly object             _lock    = new();
    private readonly List<QueuedClient> _clients = [];

    public IReadOnlyList<QueuedClient> Line
    {
        get
        {
            lock (_lock)
            {
                DropExpired();
                return _clients.ToList();
            }
        }
    }

    public Place Join(string client, string reason, Checkout checkout)
    {
        lock (_lock)
        {
            DropExpired();
            int index = _clients.FindIndex(q => q.Client == client);
            if (index < 0) _clients.Add(new QueuedClient(client, reason, checkout.Root, DateTime.UtcNow, null));
            else _clients[index] = _clients[index] with { Reason = reason, Checkout = checkout.Root, LeftUtc = null };
            return new Place(this, client);
        }
    }

    // Bot: Nobody waiting is ahead of client. Holders refreshing their own lease never ask.
    public bool IsNext(string client)
    {
        lock (_lock)
        {
            DropExpired();
            QueuedClient? first = _clients.FirstOrDefault(q => q.Waiting);
            return first == null || first.Client == client;
        }
    }

    // Bot: What the lease holder hears with each answer while others wait. Information only; when to release is the
    // skill's rule, so the holder isn't pushed to drop a test halfway.
    public string? NoticeFor(string holder)
    {
        IReadOnlyList<QueuedClient> others = Line.Where(q => q.Waiting && q.Client != holder).ToList();
        if (others.Count == 0) return null;

        string agents = others.Count == 1 ? "1 agent" : $"{others.Count} agents";
        return $"Harness queue: {agents} waiting, the first for {others[0].WaitedSeconds / 60} min.";
    }

    // Bot: 1-based, or null when client has no place.
    public int? PositionOf(string client)
    {
        lock (_lock)
        {
            DropExpired();
            int index = _clients.FindIndex(q => q.Client == client);
            return index < 0 ? null : index + 1;
        }
    }

    public void Remove(string client)
    {
        lock (_lock) _clients.RemoveAll(q => q.Client == client);
    }

    private void Leave(string client)
    {
        lock (_lock)
        {
            int index = _clients.FindIndex(q => q.Client == client);
            if (index >= 0) _clients[index] = _clients[index] with { LeftUtc = DateTime.UtcNow };
        }
    }

    private void DropExpired()
        => _clients.RemoveAll(q => q.LeftUtc is { } left && DateTime.UtcNow - left > KeepPlaceFor);

    // Bot: A client's place while its wait runs; disposing it starts the KeepPlaceFor hold, unless the lease came first.
    internal sealed class Place(HarnessQueue queue, string client) : IDisposable
    {
        public void Dispose() => queue.Leave(client);
    }
}
