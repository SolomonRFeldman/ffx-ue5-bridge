using System;
using System.Collections.Generic;
using System.Diagnostics;

namespace FfxGameHarness;

// Bot: Kills the harness-owned processes of one name. Returns the pids it killed; one already gone is only forgotten.
internal sealed class OwnedProcessStopper(HarnessOwnership ownership)
{
    public IReadOnlyList<int> Stop(string name, TimeSpan timeout)
    {
        var killed = new List<int>();
        foreach (int pid in ownership.OwnedPids(name))
        {
            try
            {
                Process process = Process.GetProcessById(pid);
                process.Kill();
                if (!process.WaitForExit(timeout)) throw new HarnessException($"{name} pid {pid} didn't exit within {timeout.TotalSeconds:0}s of being killed");
                killed.Add(pid);
            }
            catch (ArgumentException) { }
            ownership.Forget(pid);
        }
        return killed;
    }
}
