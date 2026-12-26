using System;
using System.IO.MemoryMappedFiles;
using System.Runtime.InteropServices;
using System.Threading;

using static FfxUe5.FrameGateLayout;

namespace FfxUe5;

// Bot: Mod side of FFX_UE5_FrameGate, shared with the plugin's FFXFrameClock and ffx-game-harness.
internal static unsafe class FrameGateChannel
{
    private static readonly MemoryMappedFile         _mmf  = MemoryMappedFile.CreateOrOpen(MmfName, Size);
    private static readonly MemoryMappedViewAccessor _view = _mmf.CreateViewAccessor();
    private static readonly byte*                    _base = AcquireBase();

    public static readonly EventWaitHandle ReleaseEvent = new(false, EventResetMode.AutoReset, ReleaseEventName);

    private static byte* AcquireBase()
    {
        byte* pointer = null;
        _view.SafeMemoryMappedViewHandle.AcquirePointer(ref pointer);
        return pointer;
    }

    private static uint Read(int offset) => Volatile.Read(ref *(uint*)(_base + offset));

    private static void Write(int offset, uint value) => Volatile.Write(ref *(uint*)(_base + offset), value);

    public static bool UeAlive => unchecked(GetTickCount() - Read(OffUeHeartbeat)) < HeartbeatStaleMilliseconds;

    public static void Heartbeat() => Write(OffFfxHeartbeat, GetTickCount());

    // Bot: The clock UE5 stamps and checks heartbeats with. Environment.TickCount runs up to 16 ms ahead of it, and a
    // heartbeat from the future reads as stale.
    [DllImport("kernel32.dll")]
    private static extern uint GetTickCount();

    public static uint Released => Read(OffReleased);

    public static uint Consumed
    {
        get => Read(OffConsumed);
        set => Write(OffConsumed, value);
    }

    public static uint Cadence
    {
        set => Write(OffCadence, value);
    }

    // Bot: The FFX frames UE5 may still read mirror pixels of, under a seqlock version (odd while UE5 writes). False when
    // UE5 wrote while they were read.
    public static bool TryReadHeldMirrorFrames(Span<uint> frames, out int count)
    {
        uint version = Read(OffHeldMirrorVersion);
        count = (int)Math.Min(Read(OffHeldMirrorCount), (uint)HeldMirrorFrameCapacity);
        for (int index = 0; index < count; index++) frames[index] = Read(OffHeldMirrorFrames + index * sizeof(uint));

        return (version & 1) == 0 && Read(OffHeldMirrorVersion) == version;
    }

    public static uint BootHold
    {
        set => Write(OffBootHold, value);
    }

    public static uint FfxSession
    {
        set => Write(OffFfxSession, value);
    }

    public static uint BootHoldRelease => Read(OffBootHoldRelease);
}
