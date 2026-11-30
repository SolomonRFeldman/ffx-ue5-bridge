using System;
using System.IO.MemoryMappedFiles;
using System.Threading;

namespace FfxUe5;

// Bot: The shared section between FrameGateModule and the plugin's FFXFrameClock: UE5 releases ticks, FFX consumes
// them, and each side keeps a heartbeat so the other stops waiting on it once it's gone.
internal static unsafe class FrameGateChannel
{
    private const string MmfName = "FFX_UE5_FrameGate";
    private const int    Size    = 64;

    private const int OffReleased     = 4;
    private const int OffConsumed     = 8;
    private const int OffCadence      = 12;
    private const int OffUeHeartbeat  = 16;
    private const int OffFfxHeartbeat = 20;
    private const int OffHeldMirrorVersion = 24;
    private const int OffHeldMirrorCount   = 28;
    private const int OffHeldMirrorFrames  = 32;

    public const int HeldMirrorFrameCapacity = 8;

    private const uint HeartbeatStaleMilliseconds = 250;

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

    public static bool UeAlive => unchecked((uint)Environment.TickCount - Read(OffUeHeartbeat)) < HeartbeatStaleMilliseconds;

    public static void Heartbeat() => Write(OffFfxHeartbeat, unchecked((uint)Environment.TickCount));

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
}
