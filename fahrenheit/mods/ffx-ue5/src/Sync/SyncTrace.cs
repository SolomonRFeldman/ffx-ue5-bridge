using System.Diagnostics;
using System.IO.MemoryMappedFiles;
using System.Threading;

namespace FfxUe5;

// Bot: Numbers match EFFXSyncTraceEvent in the plugin's FFXSyncTrace.h.
internal enum SyncTraceEvent : uint
{
    FfxCommit     = 1,
    FfxPreUpdate  = 2,
    FfxPostUpdate = 3,
    FfxPresent    = 4,
    FfxPublished  = 5,
    FfxStepBegin  = 6,
    FfxEarlyFrame = 7,
}

// Bot: Proof of concept. QPC-stamped events in a ring shared with the plugin's FFXSyncTrace and an external probe,
// so stages in both processes read on one clock.
internal static unsafe class SyncTrace
{
    private const string MmfName     = "FFX_UE5_SyncTrace";
    private const int    HeaderBytes = 64;
    private const int    RecordBytes = 32;
    private const int    RecordCount = 1 << 16;

    private static readonly MemoryMappedFile         _mmf  = MemoryMappedFile.CreateOrOpen(MmfName, HeaderBytes + RecordBytes * RecordCount);
    private static readonly MemoryMappedViewAccessor _view = _mmf.CreateViewAccessor();
    private static readonly byte*                    _base = AcquireBase();

    private static byte* AcquireBase()
    {
        byte* pointer = null;
        _view.SafeMemoryMappedViewHandle.AcquirePointer(ref pointer);
        return pointer;
    }

    public static void Mark(SyncTraceEvent traceEvent, uint a = 0, uint b = 0, uint c = 0)
    {
        long  stamp  = Stopwatch.GetTimestamp();
        int   index  = Interlocked.Increment(ref *(int*)_base) - 1;
        byte* record = _base + HeaderBytes + (index & (RecordCount - 1)) * RecordBytes;

        *(long*)record        = stamp;
        *(uint*)(record + 8)  = (uint)traceEvent;
        *(uint*)(record + 12) = a;
        *(uint*)(record + 16) = b;
        *(uint*)(record + 20) = c;
        Volatile.Write(ref *(int*)(record + 24), index + 1);
    }
}
