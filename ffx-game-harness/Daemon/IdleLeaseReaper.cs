using System;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Ends a lease whose holder has made no harness call for IdleLimit, which stops the harness's FFX and editor, so an
// agent that went quiet, or a hand-off the user never answered, doesn't leave them running. The holder's hand-off ends
// with it; a claim the user made themselves keeps the lease.
internal sealed class IdleLeaseReaper(HarnessLease lease, HarnessOwnership ownership, DaemonLog log)
{
    private static readonly TimeSpan IdleLimit  = TimeSpan.FromMinutes(30);
    private static readonly TimeSpan CheckEvery = TimeSpan.FromMinutes(1);

    public async Task RunAsync(CancellationToken ct)
    {
        using var timer = new PeriodicTimer(CheckEvery);
        try
        {
            while (await timer.WaitForNextTickAsync(ct)) Reap();
        }
        catch (OperationCanceledException) { }
    }

    private void Reap()
    {
        try
        {
            if (lease.EndIdle(IdleLimit, holder => ownership.EndHandOverBy(holder.Client)) is { } ended)
                log.Info($"lease ended: {ended.Client} made no harness call for {IdleLimit.TotalMinutes} minutes");
        }
        // Bot: The lease is already free when a stop throws; the next acquire's tearDown retries it.
        catch (Exception ex)
        {
            log.Error($"ending an idle lease failed: {ex.Message}");
        }
    }
}
