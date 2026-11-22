using System;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes the clip each FFX actor last started, one record per actor slot, plus the game tick, read by the
// plugin's FFXActorAnimationChannel.h while FFX waits at the frame gate. Each actor array FFX allocates gets its own
// generation, sized to it and with no clips; versions keep counting so none repeats.
internal sealed class ActorAnimationChannel
{
    public const string AnchorName = "FFX_UE5_ActorAnimation";

    private const uint LayoutVersion = 5;

    private const int OffTick       = 0;
    private const int OffActorCount = 4;
    private const int OffRecords    = 16;
    private const int RecordStride  = 64;

    private const int RecVersion     = 0;
    private const int RecStartTick   = 4;
    private const int RecModelId     = 8;
    private const int RecClipIndex   = 10;
    private const int RecStartFrame  = 12;
    private const int RecEndFrame    = 16;
    private const int RecLoopMode    = 20;
    private const int RecBlendFrames = 22;
    private const int RecMotionId    = 24;
    private const int RecKeyLength   = 28;
    private const int RecKey         = 32;
    private const int RecKeyCapacity = RecordStride - RecKey;

    private readonly GenerationalSection _section = new(AnchorName, LayoutVersion);

    private (nint Base, int Count)? _actorArray;
    private uint                    _tick;
    private uint                    _version;

    public bool IsOpen => _section.IsOpen;

    public void Open(FhLogger logger) => _section.Open(logger);

    // Bot: Game thread at PreUpdate: the tick of the game update about to run.
    public void AdvanceTick()
    {
        FollowActorArray();
        _section.WriteUInt32(OffTick, ++_tick);
    }

    // Bot: Stamped with the current game update's tick, so elapsed frames read 0 on the first tick UE5 sees the new clip.
    public void PublishClipStart(in ActorClipStart start)
    {
        byte[] key = Encoding.ASCII.GetBytes(start.BankKey);
        if (key.Length > RecKeyCapacity) throw new ArgumentException($"bank key {start.BankKey} exceeds {RecKeyCapacity} bytes");

        FollowActorArray();
        if (start.Slot >= _actorArray!.Value.Count) throw new ArgumentOutOfRangeException(nameof(start), $"slot {start.Slot} is past FFX's {_actorArray.Value.Count} actors");

        int at = OffRecords + start.Slot * RecordStride;

        _section.WriteUInt32(at + RecVersion,     ++_version);
        _section.WriteUInt32(at + RecStartTick,   _tick);
        _section.WriteUInt16(at + RecModelId,     start.ModelId);
        _section.WriteInt16 (at + RecClipIndex,   (short)start.ClipIndex);
        _section.WriteUInt32(at + RecStartFrame,  (uint)start.StartFrame);
        _section.WriteUInt32(at + RecEndFrame,    (uint)start.EndFrame);
        _section.WriteInt16 (at + RecLoopMode,    start.LoopMode);
        _section.WriteInt16 (at + RecBlendFrames, start.BlendFrames);
        _section.WriteUInt32(at + RecMotionId,    (uint)start.MotionId);
        _section.WriteByte  (at + RecKeyLength,   (byte)key.Length);
        _section.WriteBytes (at + RecKey, key, key.Length);
    }

    // Bot: Game thread, also at PostUpdate, so an actor array FFX allocated during the update shows before UE5 reads.
    public void FollowActorArray()
    {
        (nint Base, int Count) actorArray = ActorArray.Shape;
        if (actorArray == _actorArray) return;

        _actorArray = actorArray;

        _section.Replace(OffRecords + actorArray.Count * RecordStride);
        _section.WriteUInt32(OffTick, _tick);
        _section.WriteUInt32(OffActorCount, (uint)actorArray.Count);
        _section.Publish();
    }
}
