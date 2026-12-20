using System;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes what FFX shows on each actor, one record per actor slot: the clip and the frame of it FFX last decoded,
// plus the game tick, read by the plugin's FFXActorAnimationChannel.h while FFX waits at the frame gate. A clip FFX
// starts waits here until FFX first decodes it, so a clip started after the decode shows from the next update, as in
// FFX. Each actor array FFX allocates gets its own generation, sized to it and with no clips; versions keep counting
// so none repeats. Each record also carries the actor's babble: whether it is talking, and the site of the last babble a
// script started on it, until another actor takes the slot.
internal sealed class ActorAnimationChannel
{
    public const string AnchorName = "FFX_UE5_ActorAnimation";

    private const uint LayoutVersion = 11;

    private const int OffTick       = 0;
    private const int OffActorCount = 4;
    private const int OffRecords    = 16;
    private const int RecordStride  = 112;

    private const int RecVersion      = 0;
    private const int RecModelId      = 4;
    private const int RecClipIndex    = 6;
    private const int RecStartFrame   = 8;
    private const int RecEndFrame     = 12;
    private const int RecLoopMode     = 16;
    private const int RecBlendFrames  = 18;
    private const int RecMotionId     = 20;
    private const int RecShownTick    = 24;
    private const int RecShownFrame   = 28;
    private const int RecShownStep    = 32;
    private const int RecMotionOffset = 36;
    private const int RecMotionFrames = 40;
    private const int RecKeyLength    = 44;
    private const int RecKey          = 48;
    private const int RecKeyCapacity  = RecBabbleVersion - RecKey;

    private const int RecBabbleVersion        = 80;
    private const int RecBabbleStartTick      = 84;
    private const int RecBabbleOffset         = 88;
    private const int RecBabbleScriptLength   = 92;
    private const int RecTalking              = 93;
    private const int RecBabbleScript         = 96;
    private const int RecBabbleScriptCapacity = RecordStride - RecBabbleScript;

    private readonly GenerationalSection _section = new(AnchorName, LayoutVersion);

    private (nint Base, int Count)? _actorArray;
    private ActorClipStart?[]       _pendingStarts = [];
    private ushort[]                _babblerModels = [];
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

    public void QueueClipStart(in ActorClipStart start)
    {
        if (Encoding.ASCII.GetByteCount(start.BankKey) > RecKeyCapacity) throw new ArgumentException($"bank key {start.BankKey} exceeds {RecKeyCapacity} bytes");

        RecordAt(start.Slot);
        _pendingStarts[start.Slot] = start;
    }

    public void PublishClipFrame(in ActorClipFrame frame)
    {
        int at = RecordAt(frame.Slot);
        if (_pendingStarts[frame.Slot] is ActorClipStart start)
        {
            WriteClipStart(at, start);
            _pendingStarts[frame.Slot] = null;
        }

        _section.WriteUInt32(at + RecShownTick,  _tick);
        _section.WriteUInt32(at + RecShownFrame, (uint)frame.Position);
        _section.WriteUInt32(at + RecShownStep,  (uint)frame.Step);
    }

    public void PublishBabbleStart(in BabbleStart start)
    {
        byte[] script = Encoding.ASCII.GetBytes(start.Site.Script);
        if (script.Length > RecBabbleScriptCapacity) throw new ArgumentException($"script name {start.Site.Script} exceeds {RecBabbleScriptCapacity} bytes");

        int at = RecordAt(start.Slot);
        ActorArray.TryReadEnabledModel(start.Slot, out _babblerModels[start.Slot]);
        _section.WriteUInt32(at + RecBabbleVersion,      ++_version);
        _section.WriteUInt32(at + RecBabbleStartTick,    _tick);
        _section.WriteUInt32(at + RecBabbleOffset,       (uint)start.Site.Offset);
        _section.WriteByte  (at + RecBabbleScriptLength, (byte)script.Length);
        _section.WriteBytes (at + RecBabbleScript, script, script.Length);
    }

    // Bot: Game thread at PostUpdate, once every script has run.
    public void PublishBabbles()
    {
        FollowActorArray();
        for (int slot = 0; slot < _actorArray!.Value.Count; slot++)
        {
            int  at      = RecordAt(slot);
            bool enabled = ActorArray.TryReadEnabledModel(slot, out ushort modelId);
            bool talking = enabled && ActorTalking.Of(ActorArray.Address(slot));
            _section.WriteByte(at + RecTalking, (byte)(talking ? 1 : 0));

            if (!enabled || modelId != _babblerModels[slot]) _section.WriteUInt32(at + RecBabbleVersion, 0);
        }
    }

    private void WriteClipStart(int at, in ActorClipStart start)
    {
        byte[] key = Encoding.ASCII.GetBytes(start.BankKey);

        _section.WriteUInt32(at + RecVersion,     ++_version);
        _section.WriteUInt16(at + RecModelId,     start.ModelId);
        _section.WriteInt16 (at + RecClipIndex,   (short)start.ClipIndex);
        _section.WriteUInt32(at + RecStartFrame,  (uint)start.StartFrame);
        _section.WriteUInt32(at + RecEndFrame,    (uint)start.EndFrame);
        _section.WriteInt16 (at + RecLoopMode,    start.LoopMode);
        _section.WriteInt16 (at + RecBlendFrames, start.BlendFrames);
        _section.WriteUInt32(at + RecMotionId,    (uint)start.MotionId);
        _section.WriteUInt32(at + RecMotionOffset, (uint)start.Place.Offset);
        _section.WriteUInt32(at + RecMotionFrames, (uint)start.Place.MotionFrames);
        _section.WriteByte  (at + RecKeyLength,   (byte)key.Length);
        _section.WriteBytes (at + RecKey, key, key.Length);
    }

    // Bot: Game thread, also at PostUpdate, so an actor array FFX allocated during the update shows before UE5 reads.
    public void FollowActorArray()
    {
        (nint Base, int Count) actorArray = ActorArray.Shape;
        if (actorArray == _actorArray) return;

        _actorArray    = actorArray;
        _pendingStarts = new ActorClipStart?[actorArray.Count];
        _babblerModels = new ushort[actorArray.Count];

        _section.Replace(OffRecords + actorArray.Count * RecordStride);
        _section.WriteUInt32(OffTick, _tick);
        _section.WriteUInt32(OffActorCount, (uint)actorArray.Count);
        _section.Publish();
    }

    private int RecordAt(int slot)
    {
        FollowActorArray();
        if (slot >= _actorArray!.Value.Count) throw new ArgumentOutOfRangeException(nameof(slot), $"slot {slot} is past FFX's {_actorArray.Value.Count} actors");
        return OffRecords + slot * RecordStride;
    }
}
