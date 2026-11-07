using System;
using System.IO.MemoryMappedFiles;
using System.Threading;

namespace FfxUe5;

// Bot: Proof of concept. The shared section between FrameGateModule and the plugin's FFXFrameClock; the probe sets the
// mode. Mode 0 is today's free-running behaviour.
internal static unsafe class FrameGateChannel
{
    private const string MmfName = "FFX_UE5_FrameGate";
    private const int    Size    = 64;

    private const int OffMode             = 0;
    private const int OffReleased         = 4;
    private const int OffConsumed         = 8;
    private const int OffCadence          = 12;
    private const int OffHeartbeat        = 16;

    private const uint ModeInputAtCommit = 1u << 0;
    private const uint ModeClock         = 1u << 1;
    private const uint ModeFixedDelta    = 1u << 2;

    private const int HeartbeatStaleMilliseconds = 250;

    private static readonly MemoryMappedFile         _mmf  = MemoryMappedFile.CreateOrOpen(MmfName, Size);
    private static readonly MemoryMappedViewAccessor _view = _mmf.CreateViewAccessor();
    private static readonly byte*                    _base = AcquireBase();

    public static readonly EventWaitHandle ReleaseEvent = new(false, EventResetMode.AutoReset, "FFX_UE5_FrameGate_Release");

    private static byte* AcquireBase()
    {
        byte* pointer = null;
        _view.SafeMemoryMappedViewHandle.AcquirePointer(ref pointer);
        return pointer;
    }

    private static uint Read(int offset) => Volatile.Read(ref *(uint*)(_base + offset));

    private static void Write(int offset, uint value) => Volatile.Write(ref *(uint*)(_base + offset), value);

    public static bool InputAtCommit => (Read(OffMode) & ModeInputAtCommit) != 0;
    public static bool ClockEnabled  => (Read(OffMode) & ModeClock) != 0;
    public static bool FixedDelta    => (Read(OffMode) & ModeFixedDelta) != 0;

    public static bool UeAlive => unchecked(Environment.TickCount - (int)Read(OffHeartbeat)) < HeartbeatStaleMilliseconds;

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
}
