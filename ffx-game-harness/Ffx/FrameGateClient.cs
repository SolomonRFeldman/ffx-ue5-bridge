using System;
using System.IO.MemoryMappedFiles;
using System.Runtime.InteropServices;

using static FfxUe5.FrameGateLayout;

namespace FfxGameHarness;

// Bot: Harness side of FFX_UE5_FrameGate: sees a fresh FFX holding at its first frame, and releases it.
internal sealed class FrameGateClient : IDisposable
{
    private readonly MemoryMappedFile         _mmf;
    private readonly MemoryMappedViewAccessor _view;

    public FrameGateClient()
    {
        _mmf  = MemoryMappedFile.CreateOrOpen(MmfName, Size);
        _view = _mmf.CreateViewAccessor(0, Size);
    }

    private bool FfxAlive => unchecked(GetTickCount() - _view.ReadUInt32(OffFfxHeartbeat)) < HeartbeatStaleMilliseconds;

    // Bot: The clock the mod stamps the heartbeat with. Environment.TickCount leaves out time the PC spent asleep.
    [DllImport("kernel32.dll")]
    private static extern uint GetTickCount();

    public bool HeldAtBoot => FfxAlive && _view.ReadUInt32(OffBootHold) != 0;

    public void ReleaseBootHold()
    {
        uint generation = _view.ReadUInt32(OffBootHold);
        if (generation != 0) _view.Write(OffBootHoldRelease, generation);
    }

    public void Dispose()
    {
        _view.Dispose();
        _mmf.Dispose();
    }
}
