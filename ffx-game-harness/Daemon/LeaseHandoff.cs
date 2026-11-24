using System;
using System.IO;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

internal sealed record HandedOffLease(string Client, string Reason, string Checkout, DateTime SinceUtc, DateTime? IdleSinceUtc);

// Bot: Passes the lease from a daemon restarting onto a new build to its successor, through run/handoff.json. The
// successor keeps it while its holder reconnects; a holder that hasn't within ReconnectGrace has gone, and loses it.
internal sealed class LeaseHandoff(HarnessPaths paths, HarnessLease lease, ClientConnections connections, DaemonLog log)
{
    private static readonly TimeSpan ReconnectGrace = TimeSpan.FromSeconds(30);

    public void Pass()
    {
        if (lease.Current is not { } holder) return;
        var handed = new HandedOffLease(holder.Client, holder.Reason, holder.Checkout.Root, holder.SinceUtc, holder.IdleSinceUtc);
        File.WriteAllText(paths.HandoffFile, JsonSerializer.Serialize(handed, HarnessProtocol.Json));
        log.Info($"handing {holder.Client}'s lease to the next daemon");
    }

    public async Task ResumeAsync(CancellationToken ct)
    {
        if (!File.Exists(paths.HandoffFile)) return;
        HandedOffLease? handed = JsonSerializer.Deserialize<HandedOffLease>(File.ReadAllText(paths.HandoffFile), HarnessProtocol.Json);
        File.Delete(paths.HandoffFile);
        if (handed == null) return;

        lease.Restore(new LeaseHolder(handed.Client, handed.Reason, Checkout.At(handed.Checkout), handed.SinceUtc, handed.IdleSinceUtc));
        log.Info($"took over {handed.Client}'s lease from the previous daemon");

        await Task.Delay(ReconnectGrace, ct);
        if (connections.IsConnected(handed.Client)) return;
        try
        {
            if (lease.Release(handed.Client)) log.Info($"lease released: {handed.Client} didn't reconnect after the restart");
        }
        // Bot: As for a disconnect: the lease is already free, and the next acquire's tearDown retries the stop.
        catch (Exception ex)
        {
            log.Error($"tearing down {handed.Client}'s lease failed: {ex.Message}");
        }
    }
}
