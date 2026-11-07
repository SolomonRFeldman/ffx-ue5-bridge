using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes every actor's placement once per frame, stamped with the mirror's frameId, into a ring read by
// the plugin's FFXActorPlacementChannel.h. Each actor array FFX allocates gets its own generation, sized to it.
// A record's stamp is 0 while it is written, and the write count is bumped once it is complete.
internal sealed class ActorPlacementChannel
{
    public const string AnchorName = "FFX_UE5_ActorPlacement";

    private const uint LayoutVersion  = 2;
    private const uint RecordCapacity = 16;

    private const int OffWriteCount = 0;
    private const int OffActorCount = 4;
    private const int OffRecords    = 16;

    private const int RecFrameId = 0;
    private const int RecSlots   = 16;

    private readonly GenerationalSection _section = new(AnchorName, LayoutVersion);

    private readonly object _writeLock = new();

    private (nint Base, int Count)? _actorArray;
    private uint                    _writeCount;
    private uint                    _lastFrameId;

    public void Open(FhLogger logger) => _section.Open(logger);

    // Bot: Game thread at PostUpdate for the frame FFX will present next, and the render thread at Present when that
    // guess missed. A second publish for the same frame rewrites its record, so a reader never finds two.
    public void Publish(uint frameId)
    {
        if (!_section.IsOpen) return;

        lock (_writeLock) PublishLocked(frameId);
    }

    private void PublishLocked(uint frameId)
    {
        FollowActorArray();

        bool rewrite = _writeCount > 0 && frameId == _lastFrameId;
        uint index = rewrite ? _writeCount - 1 : _writeCount;
        _lastFrameId = frameId;

        int actorCount = _actorArray!.Value.Count;
        int at = OffRecords + (int)(index % RecordCapacity) * RecordStride(actorCount);

        _section.WriteUInt32(at + RecFrameId, 0);
        Thread.MemoryBarrier();

        for (int slot = 0; slot < actorCount; slot++)
        {
            ActorPlacement placement = ActorPlacementReader.Read(slot);
            _section.WriteStruct(at + RecSlots + slot * ActorPlacement.Size, ref placement);
        }

        Thread.MemoryBarrier();
        _section.WriteUInt32(at + RecFrameId, frameId);
        if (!rewrite) _section.WriteUInt32(OffWriteCount, ++_writeCount);
    }

    private void FollowActorArray()
    {
        (nint Base, int Count) actorArray = ActorArray.Shape;
        if (actorArray == _actorArray) return;

        _actorArray = actorArray;
        _writeCount = 0;

        _section.Replace(OffRecords + (int)RecordCapacity * RecordStride(actorArray.Count));
        _section.WriteUInt32(OffActorCount, (uint)actorArray.Count);
        _section.Publish();
    }

    private static int RecordStride(int actorCount) => RecSlots + actorCount * ActorPlacement.Size;
}
