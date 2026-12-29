using System;

namespace FfxUe5;

// Bot: Sends UE5 what FFX plays on each actor. A clip FFX starts waits here until FFX first decodes it, so one started after the
// decode shows from the next update, as in FFX. Each actor array FFX allocates starts with no clips; versions keep counting, so
// none repeats. A slot out of use shows no clip until FFX decodes one there again. A babble lasts until another actor takes the slot.
internal sealed class ActorAnimationPublisher
{
    // Bot: FFX keeps clip frames as fixed point, frame << 8.
    private const float FixedFramesPerFrame = 256.0f;

    private readonly StateSender<ActorAnimations> _channel = Ue5Channels.SendState<ActorAnimations>("ffx.actors.animation");

    private (nint Base, int Count, int Number)? _actorArray;
    private ActorAnimation[]  _animations    = [];
    private ActorClipStart?[] _pendingStarts = [];
    private ActorClip[]       _clips         = [];
    private uint[]            _motionVersions = [];
    private ushort[]          _babblerModels = [];
    private uint              _tick;
    private uint              _version;

    // Bot: Before each of FFX's updates.
    public void AdvanceTick() => _tick++;

    public void QueueClipStart(in ActorClipStart start)
    {
        FollowActorArray();
        _pendingStarts[start.Slot] = start;
        if (start.StartsMotion) _motionVersions[start.Slot] = ++_version;
    }

    public void ShowClipFrame(in ActorClipFrame frame)
    {
        FollowActorArray();
        if (_pendingStarts[frame.Slot] is ActorClipStart start)
        {
            _clips[frame.Slot]         = ClipOf(start);
            _pendingStarts[frame.Slot] = null;
        }

        var shown = new ActorClipShown(_tick, frame.Position / FixedFramesPerFrame, frame.Step / FixedFramesPerFrame);
        _animations[frame.Slot] = _animations[frame.Slot] with { Start = _clips[frame.Slot], Shown = shown };
    }

    public void StartBabble(in BabbleStart start)
    {
        FollowActorArray();
        ActorArray.TryReadEnabledModel(start.Slot, out _babblerModels[start.Slot]);
        var babble = new ActorBabble(true, ++_version, _tick, $"{start.Site.Script}/{start.Site.Offset}");
        _animations[start.Slot] = _animations[start.Slot] with { Babble = babble };
    }

    // Bot: Once the update has ended, and every script has run.
    public void Publish()
    {
        FollowActorArray();
        for (int slot = 0; slot < _animations.Length; slot++) FollowActor(slot);
        _channel.Set(new ActorAnimations(_tick, _animations));
    }

    private void FollowActor(int slot)
    {
        bool enabled = ActorArray.TryReadEnabledModel(slot, out ushort modelId);
        if (!enabled) _animations[slot] = _animations[slot] with { Start = ActorClip.None, Shown = default };

        bool talking = enabled && ActorTalking.Of(ActorArray.Address(slot));

        ActorBabble babble = enabled && modelId == _babblerModels[slot] ? _animations[slot].Babble : ActorBabble.None;
        _animations[slot] = _animations[slot] with { Babble = babble with { Talking = talking } };
    }

    private ActorClip ClipOf(in ActorClipStart start) => new(
        ++_version, _motionVersions[start.Slot], start.ModelId, start.BankKey, start.ClipIndex, start.StartFrame, start.EndFrame,
        start.LoopMode, start.BlendFrames, start.MotionId, start.Place.Offset, start.Place.MotionFrames);

    private void FollowActorArray()
    {
        (nint Base, int Count, int Number) actorArray = ActorArray.Allocation;
        if (actorArray == _actorArray) return;

        _actorArray    = actorArray;
        _pendingStarts = new ActorClipStart?[actorArray.Count];
        _clips         = new ActorClip[actorArray.Count];
        _motionVersions = new uint[actorArray.Count];
        _babblerModels = new ushort[actorArray.Count];
        _animations    = new ActorAnimation[actorArray.Count];
        Array.Fill(_clips, ActorClip.None);
        Array.Fill(_animations, new ActorAnimation(ActorClip.None, default, ActorBabble.None));
    }
}
