using System;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: The harness at a glance: who holds it, who waits for it, which of its processes run and whose they are, FFX's
// state and UE5's frames.
internal sealed class HarnessStatus(HarnessOwnership ownership, HarnessLease lease, HarnessQueue queue, FfxCommands ffx,
                                    FrameGateClient frameGate, Ue5FrameRateReader ue5FrameRate)
{
    public async Task<object> ReportAsync(CancellationToken ct)
    {
        UserHold user = ownership.Evaluate();
        bool ticking = await ffx.IsTickingAsync(ct);
        return new
        {
            DaemonPid = Environment.ProcessId,
            UserHoldsHarness = user.Holds,
            UserReason = user.Reason,
            Lease = lease.Current,
            Queue = queue.Line,
            Processes = ownership.Survey(),
            FfxTicking = ticking,
            FfxHeldAtBoot = !ticking && frameGate.HeldAtBoot,
            Ffx = ticking ? ffx.LastSnapshot() : null,
            Ue5Frames = ue5FrameRate.Read(),
        };
    }
}
