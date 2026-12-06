using System;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Ends a lease whose holder has made no harness call for IdleLimit, which stops the harness's FFX and editor, so an
// agent that went quiet, or a hand-off the user never answered, doesn't leave them running. Someone playing the harness's
// game keeps the lease active as a call would, so neither this nor a waiting agent takes it from them. The holder's
// hand-off ends with it; a claim the user made themselves keeps the lease.
internal sealed class IdleLeaseReaper(HarnessLease lease, HarnessOwnership ownership, PlayerPresence presence, DaemonLog log)
{
    private static readonly TimeSpan IdleLimit  = TimeSpan.FromMinutes(30);
    private static readonly TimeSpan CheckEvery = TimeSpan.FromSeconds(20);

    private bool _playing;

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
            NotePlaying();
            if (lease.EndIdle(IdleLimit, holder => ownership.EndHandOverBy(holder.Client)) is { } ended)
                log.Info($"lease ended: {ended.Client} made no harness call for {IdleLimit.TotalMinutes} minutes");
        }
        // Bot: The lease is already free when a stop throws; the next acquire's tearDown retries it.
        catch (Exception ex)
        {
            log.Error($"ending an idle lease failed: {ex.Message}");
        }
    }

    private void NotePlaying()
    {
        bool playing = presence.IsPlaying();
        if (playing) lease.RestartIdle();
        if (playing == _playing) return;
        _playing = playing;
        log.Info(playing ? $"someone is playing the harness's game; {lease.Current?.Client ?? "no one"}'s lease counts as active"
                         : "nobody is playing the harness's game");
    }
}
