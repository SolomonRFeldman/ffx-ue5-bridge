using System;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: The harness at a glance: who holds it, which of its processes run and whose they are, and FFX's state.
internal sealed class HarnessStatus(HarnessOwnership ownership, HarnessLease lease, FfxCommands ffx)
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
            Processes = ownership.Survey(),
            FfxTicking = ticking,
            Ffx = ticking ? ffx.LastSnapshot() : null,
        };
    }
}
